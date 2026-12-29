#pragma once

// Private original transaction lifecycle shared by the default Raw wrapper
// and separately compiled, explicit Raw/Fill wrapper. No runtime policy
// selection, dynamic callbacks or new backend authority.
#include "flzip_raw_create.hpp"

#include <algorithm>
#include <type_traits>
#include <new>
#include <stdexcept>
#include <utility>

namespace flitzzip::clean_raw_v1_create {
namespace detail {
struct RawCodec;
struct FillCodec;
inline bool valid_identity(const Identity& id) noexcept {
    return id.volume != 0U && (id.high != 0U || id.low != 0U);
}
inline bool valid_parent(const Parent& parent) noexcept {
    return valid_identity(parent.identity) && parent.lease != 0U && parent.ordinary_directory && parent.no_reparse;
}
inline char lower_ascii(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}
inline bool folded_equal(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return lower_ascii(x) == lower_ascii(y); });
}
inline bool aliases_branch(std::string_view a, std::string_view b) noexcept {
    while (!a.empty() && !b.empty()) {
        const auto ai = a.find('/');
        const auto bi = b.find('/');
        const auto x = a.substr(0U, ai);
        const auto y = b.substr(0U, bi);
        if (!folded_equal(x, y))
            return false;
        if (x != y)
            return true;
        if (ai == std::string_view::npos || bi == std::string_view::npos)
            return false;
        a.remove_prefix(ai + 1U);
        b.remove_prefix(bi + 1U);
    }
    return false;
}
inline Status shape_status(raw::Status status) noexcept {
    switch (status) {
    case raw::Status::ok:
        return Status::running;
    case raw::Status::count:
        return Status::count;
    case raw::Status::path:
        return Status::path;
    case raw::Status::conflict:
        return Status::conflict;
    case raw::Status::extent:
        return Status::extent;
    case raw::Status::allocation:
        return Status::allocation;
    default:
        return Status::wire;
    }
}
struct Packed {
    Status status{Status::wire};
    std::vector<raw::Byte> archive;
};
}  // namespace detail

class Controller {
  public:
    Controller(Backend& backend, State& state) noexcept : b_(backend), s_(state) {}

    template <class Codec>
    Status run(const Codec& codec, std::span<const ExpectedSource> expected, const Parent& source,
               const Parent& destination, std::string_view final_leaf) noexcept {
        static_assert(std::is_same_v<Codec, detail::RawCodec> || std::is_same_v<Codec, detail::FillCodec>);
        if (s_.status_ != Status::unused)
            return s_.status_;
        s_.status_ = Status::running;
        const auto preflight_status = preflight(expected, source, destination, final_leaf);
        if (preflight_status != Status::running)
            return finish(preflight_status, Phase::preflight);
        if (codec.stopped())
            return finish(Status::stopped_no_io, Phase::preflight);
        if (!acquire_sources() || !read_sources() || !recheck_sources() || !retire_sources())
            return abort_before_publish();
        s_.phase_ = Phase::pack_verify;
        const auto packed = pack_verify(codec);
        if (packed != Status::running)
            return finish(packed, Phase::pack_verify);
        if (!begin_staging() || !prepare_staging())
            return abort_before_publish();
        return publish();
    }

  private:
    Backend& b_;
    State& s_;
    bool stopped_{};

    Status finish(Status status, Phase phase) noexcept {
        s_.status_ = status;
        s_.phase_ = phase;
        return status;
    }
    bool mark_unknown(Slot* slot = nullptr) noexcept {
        if (slot != nullptr)
            slot->life = Life::unknown;
        finish(Status::unknown, s_.phase_);
        return false;
    }
    bool start(Phase phase, bool poll = true) noexcept {
        if (s_.status_ != Status::running)
            return false;
        s_.phase_ = phase;
        if (s_.calls_ >= max_backend_calls || (poll && s_.polls_ >= max_stop_polls))
            return mark_unknown();
        if (poll) {
            ++s_.polls_;
            if (b_.stop_requested()) {
                stopped_ = true;
                return false;
            }
        }
        ++s_.calls_;
        return true;
    }
    [[nodiscard]] std::string_view final_name() const noexcept {
        return {s_.final_leaf_.data(), s_.final_size_};
    }
    [[nodiscard]] raw::Output source_output(std::size_t i) noexcept {
        const auto& r = s_.records_[i];
        return raw::Output(s_.source_).subspan(r.offset, r.extent);
    }
    [[nodiscard]] raw::View source_view(std::size_t i) const noexcept {
        const auto& r = s_.records_[i];
        return raw::View(s_.source_).subspan(r.offset, r.extent);
    }
    [[nodiscard]] raw::View archive() const noexcept {
        return raw::View(s_.archive_);
    }

    bool root_pair_valid(const Parent& source, const Parent& destination) const noexcept {
        if (!detail::valid_parent(source) || !detail::valid_parent(destination) || !destination.private_staging)
            return false;
        return (source.identity == destination.identity) == (source.lease == destination.lease);
    }
    Status copy_roster(std::span<const ExpectedSource> expected, const Parent& source,
                       const Parent& destination) noexcept {
        for (const auto& in : expected) {
            if (in.path.empty() || in.path.size() > raw::max_path)
                return Status::path;
            if (in.extent > raw::max_member || in.extent > raw::max_logical - s_.logical_)
                return Status::extent;
            if (!detail::valid_identity(in.identity) || in.identity.volume != source.identity.volume ||
                in.identity == source.identity || in.identity == destination.identity)
                return Status::identity;
            for (std::size_t j = 0U; j < s_.count_; ++j) {
                if (s_.records_[j].identity == in.identity)
                    return Status::identity;
            }
            auto& out = s_.records_[s_.count_++];
            std::copy(in.path.begin(), in.path.end(), out.path.begin());
            out.path_size = in.path.size();
            out.extent = in.extent;
            out.identity = in.identity;
            s_.logical_ += in.extent;
        }
        for (std::size_t i = 1U; i < s_.count_; ++i) {
            const auto next = s_.records_[i];
            auto at = i;
            while (at != 0U && next.name() < s_.records_[at - 1U].name()) {
                s_.records_[at] = s_.records_[at - 1U];
                --at;
            }
            s_.records_[at] = next;
        }
        std::size_t cursor = 0U;
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            s_.records_[i].offset = cursor;
            cursor += s_.records_[i].extent;
        }
        return cursor == s_.logical_ ? Status::running : Status::extent;
    }
    Status check_paths() const noexcept {
        std::array<raw::InputMember, raw::max_members> empty{};
        for (std::size_t i = 0U; i < s_.count_; ++i)
            empty[i].path = s_.records_[i].name();
        // These bounded dummy archives are discarded before allocating
        // source, restore and eventual real archive bodies.
        const auto shape = raw::pack(std::span<const raw::InputMember>(empty).first(s_.count_));
        if (shape.status != raw::Status::ok)
            return detail::shape_status(shape.status);
        // The raw wire accepts distinct leaves below differently cased
        // directory spellings. The application roster must also be safe
        // for the original extraction controller's sibling identity rule.
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            const auto name = s_.records_[i].name();
            if (s_.source_parent_.identity == s_.destination_parent_.identity &&
                detail::folded_equal(name.substr(0U, name.find('/')), final_name()))
                return Status::conflict;
            for (std::size_t j = 0U; j < i; ++j) {
                if (detail::aliases_branch(name, s_.records_[j].name()))
                    return Status::conflict;
            }
        }
        const std::array<raw::InputMember, 1U> final{{{final_name(), {}}}};
        return detail::shape_status(raw::pack(final).status);
    }
    Status allocate_bodies() noexcept {
        std::size_t biggest = 0U;
        for (std::size_t i = 0U; i < s_.count_; ++i)
            biggest = std::max(biggest, s_.records_[i].extent);
        try {
            s_.source_.resize(s_.logical_);
            s_.whole_.resize(s_.logical_);
            s_.member_.resize(biggest);
        } catch (const std::bad_alloc&) {
            return Status::allocation;
        } catch (const std::length_error&) {
            return Status::allocation;
        }
        if (s_.source_.capacity() > raw::max_logical || s_.whole_.capacity() > raw::max_logical ||
            s_.member_.capacity() > raw::max_member)
            return Status::allocation;
        return Status::running;
    }
    Status preflight(std::span<const ExpectedSource> expected, const Parent& source, const Parent& destination,
                     std::string_view final_leaf) noexcept {
        if (expected.empty() || expected.size() > raw::max_members)
            return Status::count;
        if (!root_pair_valid(source, destination))
            return Status::parent;
        if (final_leaf.empty() || final_leaf.size() > raw::max_segment ||
            final_leaf.find('/') != std::string_view::npos || final_leaf.find('\\') != std::string_view::npos)
            return Status::path;
        s_.source_parent_ = source;
        s_.destination_parent_ = destination;
        s_.final_size_ = final_leaf.size();
        std::copy(final_leaf.begin(), final_leaf.end(), s_.final_leaf_.begin());
        const auto roster = copy_roster(expected, source, destination);
        if (roster != Status::running)
            return roster;
        const auto shape = check_paths();
        if (shape != Status::running)
            return shape;
        return allocate_bodies();
    }

    bool token_valid(const Owner& owner) const noexcept {
        return owner.token != 0U && owner.token != s_.source_parent_.lease &&
               owner.token != s_.destination_parent_.lease;
    }
    bool source_owner_valid(std::size_t i) const noexcept {
        const auto& owner = s_.source_slots_[i].owner;
        if (owner.identity != s_.records_[i].identity || !token_valid(owner))
            return false;
        for (std::size_t j = 0U; j < i; ++j) {
            if (owner.token == s_.source_slots_[j].owner.token)
                return false;
        }
        return true;
    }
    bool acquire_sources() noexcept {
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            auto& slot = s_.source_slots_[i];
            if (!start(Phase::open_source))
                return false;
            const auto outcome = b_.open_source(s_.source_parent_, s_.records_[i], slot.owner);
            if (outcome == Outcome::known_refused && slot.owner == Owner{})
                return false;
            if (outcome != Outcome::known_ok || !source_owner_valid(i))
                return mark_unknown(&slot);
            slot.life = Life::held;
        }
        return true;
    }
    bool read_sources() noexcept {
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            auto& slot = s_.source_slots_[i];
            if (!start(Phase::read_source))
                return false;
            const auto receipt = b_.read_source(slot.owner, source_output(i));
            if (receipt.count > s_.records_[i].extent ||
                (receipt.outcome != Outcome::known_ok && receipt.outcome != Outcome::known_refused))
                return mark_unknown(&slot);
            if (receipt.outcome != Outcome::known_ok || !receipt.eof || receipt.count != s_.records_[i].extent)
                return false;
        }
        return true;
    }
    bool recheck_sources() noexcept {
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            auto& slot = s_.source_slots_[i];
            if (!start(Phase::verify_source))
                return false;
            const auto outcome = b_.verify_source(slot.owner, source_view(i));
            if (outcome == Outcome::known_refused)
                return false;
            if (outcome != Outcome::known_ok)
                return mark_unknown(&slot);
        }
        return true;
    }
    bool close_source(std::size_t i, bool poll) noexcept {
        auto& slot = s_.source_slots_[i];
        if (!start(Phase::close_source, poll))
            return false;
        if (b_.close_source(slot.owner) != Outcome::known_ok)
            return mark_unknown(&slot);
        slot.life = Life::closed;
        return true;
    }
    bool retire_sources() noexcept {
        for (std::size_t i = s_.count_; i > 0U; --i) {
            if (!close_source(i - 1U, true))
                return false;
        }
        return true;
    }

    template <class Codec>
    Status pack_verify(const Codec& codec) noexcept {
        std::array<raw::InputMember, raw::max_members> input{};
        std::array<raw::OutputMember, raw::max_members> output{};
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            const auto& record = s_.records_[i];
            input[i] = {record.name(), source_view(i)};
            output[i] = {record.name(), record.extent, raw::Output(s_.whole_).subspan(record.offset, record.extent)};
        }
        auto packed = codec.pack(std::span<const raw::InputMember>(input).first(s_.count_));
        if (packed.status != Status::running)
            return packed.status;
        if (packed.archive.size() > raw::max_complete || packed.archive.capacity() > raw::max_complete)
            return Status::allocation;
        s_.archive_ = std::move(packed.archive);
        const auto matched = codec.matches(archive(), s_.records(), s_.logical_);
        if (matched != Status::running)
            return matched;
        const auto verified = codec.verify_all(archive());
        if (verified != Status::running)
            return verified;
        const auto restored = codec.restore_all(archive(), std::span<const raw::OutputMember>(output).first(s_.count_));
        if (restored != Status::running)
            return restored;
        if (s_.whole_ != s_.source_)
            return Status::wire;
        s_.full_verified_ = true;
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            const auto& r = s_.records_[i];
            const auto target = raw::Output(s_.member_).first(r.extent);
            const auto member = codec.restore_member(archive(), r.name(), r.extent, target);
            if (member != Status::running)
                return member;
            if (!std::equal(target.begin(), target.end(), source_view(i).begin(), source_view(i).end()))
                return Status::wire;
            ++s_.verified_members_;
        }
        return codec.stopped() ? Status::known_abort : Status::running;
    }

    bool staging_owner_valid() const noexcept {
        const auto& owner = s_.staging_.owner;
        if (!detail::valid_identity(owner.identity) || !token_valid(owner) ||
            owner.identity.volume != s_.destination_parent_.identity.volume ||
            owner.identity == s_.source_parent_.identity || owner.identity == s_.destination_parent_.identity)
            return false;
        for (std::size_t i = 0U; i < s_.count_; ++i) {
            if (owner.identity == s_.records_[i].identity || owner.token == s_.source_slots_[i].owner.token)
                return false;
        }
        return true;
    }
    bool begin_staging() noexcept {
        auto& slot = s_.staging_;
        if (!start(Phase::begin_staging))
            return false;
        const auto outcome = b_.begin_staging(s_.destination_parent_, final_name(), slot.owner);
        if (outcome == Outcome::known_refused && slot.owner == Owner{})
            return false;
        if (outcome != Outcome::known_ok || !staging_owner_valid())
            return mark_unknown(&slot);
        slot.life = Life::held;
        return true;
    }
    bool staging_result(Outcome outcome) noexcept {
        if (outcome == Outcome::known_ok)
            return true;
        if (outcome == Outcome::known_refused)
            return false;
        return mark_unknown(&s_.staging_);
    }
    bool prepare_staging() noexcept {
        const auto& owner = s_.staging_.owner;
        if (!start(Phase::write_staging))
            return false;
        const auto written = b_.write_once(owner, archive());
        if (written.count > s_.archive_.size())
            return mark_unknown(&s_.staging_);
        if (!staging_result(written.outcome) || written.count != s_.archive_.size())
            return false;
        if (!start(Phase::flush_staging) || !staging_result(b_.flush(owner)))
            return false;
        if (!start(Phase::verify_staging) || !staging_result(b_.verify_staging(owner, archive())))
            return false;
        if (!start(Phase::prepublish) ||
            !staging_result(b_.prepublish(s_.destination_parent_, owner, final_name(), archive())))
            return false;
        return true;
    }

    Status publish() noexcept {
        auto& slot = s_.staging_;
        if (!start(Phase::publish))
            return abort_before_publish();
        const auto receipt = b_.publish_no_replace(s_.destination_parent_, slot.owner, final_name());
        if (receipt.outcome == Outcome::known_refused && !receipt.final_matches && !receipt.staging_absent &&
            receipt.staging_unchanged)
            return abort_before_publish();
        if (receipt.outcome != Outcome::known_ok || !receipt.final_matches || !receipt.staging_absent ||
            receipt.staging_unchanged) {
            slot.life = Life::unknown;
            return finish(Status::publication_unknown, Phase::publish);
        }
        s_.published_ = true;
        if (!start(Phase::verify_published, false) ||
            b_.verify_published(s_.destination_parent_, slot.owner, final_name(), archive()) != Outcome::known_ok) {
            slot.life = Life::unknown;
            return finish(Status::published_integrity_unknown, Phase::verify_published);
        }
        if (!start(Phase::close_published, false) || b_.close_staging(slot.owner) != Outcome::known_ok) {
            slot.life = Life::unknown;
            return finish(Status::published_close_unknown, Phase::close_published);
        }
        slot.life = Life::closed;
        return finish(Status::committed, Phase::close_published);
    }
    Status rollback_staging(Phase origin) noexcept {
        auto& slot = s_.staging_;
        if (!start(Phase::erase_staging, false))
            return s_.status_;
        const auto erased = b_.erase_staging(s_.destination_parent_, slot.owner);
        if (erased == Outcome::known_refused)
            return finish(Status::abort_incomplete, Phase::erase_staging);
        if (erased != Outcome::known_ok) {
            mark_unknown(&slot);
            return s_.status_;
        }
        if (!start(Phase::close_staging, false))
            return s_.status_;
        if (b_.close_staging(slot.owner) != Outcome::known_ok) {
            mark_unknown(&slot);
            return s_.status_;
        }
        slot.life = Life::deleted;
        if (!start(Phase::verify_absent, false))
            return s_.status_;
        const auto absent = b_.verify_absent(s_.destination_parent_, slot.owner);
        if (absent == Outcome::known_refused)
            return finish(Status::abort_incomplete, Phase::verify_absent);
        if (absent != Outcome::known_ok) {
            mark_unknown(&slot);
            return s_.status_;
        }
        return finish(Status::known_abort, origin);
    }
    Status abort_before_publish() noexcept {
        if (s_.status_ != Status::running)
            return s_.status_;
        const auto origin = s_.phase_;
        if (s_.staging_.life == Life::held)
            return rollback_staging(origin);
        for (std::size_t i = s_.count_; i > 0U; --i) {
            if (s_.source_slots_[i - 1U].life == Life::held && !close_source(i - 1U, false))
                return s_.status_;
        }
        return finish(stopped_ && s_.calls_ == 0U ? Status::stopped_no_io : Status::known_abort, origin);
    }
};

}  // namespace flitzzip::clean_raw_v1_create
