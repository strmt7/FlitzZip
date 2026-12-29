#include "flzip_fill_transactions.hpp"

#include "flzip_decoded_roster.hpp"
#include "flzip_raw_create_controller.hpp"
#include "flzip_raw_extract_controller.hpp"
#include "flzip_raw_fill.hpp"

namespace flitzzip::clean_raw_v1_create::detail {
namespace fill = flitzzip::clean_raw_fill;
namespace decoded = flitzzip::clean_decoded_roster;

struct FillCodec {
    const std::atomic_bool& stop;

    [[nodiscard]] static Status status(fill::Status value) noexcept {
        if (value == fill::Status::ok)
            return Status::running;
        if (value == fill::Status::allocation || value == fill::Status::budget)
            return Status::allocation;
        if (value == fill::Status::stopped)
            return Status::known_abort;
        return Status::wire;
    }
    [[nodiscard]] detail::Packed pack(std::span<const raw::InputMember> input) const noexcept {
        auto packed = fill::pack(input, fill::pack_named, stop);
        return {status(packed.status), std::move(packed.archive)};
    }
    [[nodiscard]] Status matches(raw::View archive, std::span<const SourceRecord> expected,
                                 std::size_t logical) const noexcept {
        const auto projected = decoded::project_fill(archive, decoded::Purpose::create_v1, fill::inspect_named, stop);
        if (projected.status == decoded::Status::stopped)
            return Status::known_abort;
        if (projected.status == decoded::Status::allocation || projected.status == decoded::Status::budget)
            return Status::allocation;
        const auto& roster = projected.roster;
        if (projected.status != decoded::Status::ok || roster.version() != 1U ||
            roster.complete_size() != archive.size() || roster.count() != expected.size() ||
            roster.logical_size() != logical)
            return Status::wire;
        std::size_t stored_cursor = 0U;
        for (std::size_t i = 0U; i < expected.size(); ++i) {
            const auto* got = roster.member(i);
            if (got == nullptr || got->name() != expected[i].name() || got->logical_offset() != expected[i].offset ||
                got->logical_size() != expected[i].extent || got->stored_offset() != stored_cursor ||
                got->stored_size() > roster.stored_size() - stored_cursor)
                return Status::wire;
            stored_cursor += got->stored_size();
        }
        return stored_cursor == roster.stored_size() ? Status::running : Status::wire;
    }
    [[nodiscard]] Status verify_all(raw::View archive) const noexcept {
        return status(fill::verify_all(archive, fill::restore_named, stop));
    }
    [[nodiscard]] Status restore_all(raw::View archive, std::span<const raw::OutputMember> outputs) const noexcept {
        return status(fill::restore_all(archive, outputs, fill::restore_named, stop));
    }
    [[nodiscard]] Status restore_member(raw::View archive, std::string_view path, std::size_t extent,
                                        raw::Output output) const noexcept {
        return status(fill::restore_member(archive, path, extent, output, fill::restore_named, stop));
    }
    [[nodiscard]] bool stopped() const noexcept { return stop.load(std::memory_order_relaxed); }
};

}  // namespace flitzzip::clean_raw_v1_create::detail

namespace flitzzip::clean_raw_v1_extract::detail {
namespace fill = flitzzip::clean_raw_fill;
namespace decoded = flitzzip::clean_decoded_roster;

struct FillCodec {
    const std::atomic_bool& stop;

    [[nodiscard]] decoded::Result inspect(raw::View archive) const noexcept {
        return decoded::project_fill(archive, decoded::Purpose::restore_ordinary, fill::inspect_named, stop);
    }
    [[nodiscard]] Status status(const decoded::Result& parsed) const noexcept {
        if (parsed.status == decoded::Status::ok)
            return Status::running;
        if (parsed.status == decoded::Status::alias)
            return Status::path_alias;
        if (parsed.status == decoded::Status::allocation || parsed.status == decoded::Status::budget)
            return Status::resource;
        if (parsed.status == decoded::Status::stopped)
            return Status::stopped_no_io;
        return Status::wire;
    }
    [[nodiscard]] std::size_t count(const decoded::Result& parsed) const noexcept { return parsed.roster.count(); }
    [[nodiscard]] std::size_t logical(const decoded::Result& parsed) const noexcept {
        return parsed.roster.logical_size();
    }
    [[nodiscard]] detail::LogicalMember member(const decoded::Result& parsed, std::size_t i) const noexcept {
        const auto* entry = parsed.roster.member(i);
        if (entry == nullptr)
            return {};
        return {entry->name(), entry->logical_offset(), entry->logical_size()};
    }
    [[nodiscard]] bool roster_equal(const decoded::Result& parsed,
                                    std::span<const ExpectedMember> expected) const noexcept {
        if (expected.size() != parsed.roster.count())
            return false;
        for (std::size_t i = 0U; i < expected.size(); ++i) {
            const auto* entry = parsed.roster.member(i);
            if (entry == nullptr || entry->name() != expected[i].path || entry->logical_size() != expected[i].extent)
                return false;
        }
        return true;
    }
    [[nodiscard]] Status restore_all(raw::View archive, std::span<const raw::OutputMember> outputs) const noexcept {
        const auto restored = fill::restore_all(archive, outputs, fill::restore_named, stop);
        if (restored == fill::Status::ok)
            return Status::running;
        if (restored == fill::Status::allocation || restored == fill::Status::budget)
            return Status::resource;
        if (restored == fill::Status::stopped)
            return Status::stopped_no_io;
        return Status::wire;
    }
    [[nodiscard]] bool stopped() const noexcept { return stop.load(std::memory_order_relaxed); }
};

}  // namespace flitzzip::clean_raw_v1_extract::detail

namespace flitzzip::clean_fill_transactions {
create::Status create_fill(create::Backend& backend, create::State& state,
                           std::span<const create::ExpectedSource> expected, const create::Parent& source,
                           const create::Parent& destination, std::string_view final_leaf,
                           const std::atomic_bool& stop) noexcept {
    return create::Controller(backend, state).run(create::detail::FillCodec{stop}, expected, source, destination,
                                                  final_leaf);
}

extract::Status extract_fill(extract::Backend& backend, extract::State& state, raw::View archive,
                             std::span<const extract::ExpectedMember> expected, const extract::Parent& parent,
                             std::string_view final_leaf, const std::atomic_bool& stop) noexcept {
    return extract::Controller(backend, state, parent, final_leaf).run(extract::detail::FillCodec{stop}, archive,
                                                                      expected);
}
}  // namespace flitzzip::clean_fill_transactions
