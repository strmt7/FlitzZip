#include "flzip_raw_extract_controller.hpp"

namespace flitzzip::clean_raw_v1_extract {
namespace detail {
struct RawCodec {
    [[nodiscard]] raw::MetadataResult inspect(raw::View archive) const noexcept {
        return raw::inspect_metadata(archive);
    }
    [[nodiscard]] Status status(const raw::MetadataResult& parsed) const noexcept {
        return parsed.status == raw::Status::ok ? Status::running : Status::wire;
    }
    [[nodiscard]] std::size_t count(const raw::MetadataResult& parsed) const noexcept {
        return parsed.manifest.count;
    }
    [[nodiscard]] std::size_t logical(const raw::MetadataResult& parsed) const noexcept {
        return parsed.manifest.logical;
    }
    [[nodiscard]] detail::LogicalMember member(const raw::MetadataResult& parsed, std::size_t i) const noexcept {
        const auto& record = parsed.manifest.entries[i];
        return {record.name(), record.offset, record.size};
    }
    [[nodiscard]] bool roster_equal(const raw::MetadataResult& parsed,
                                    std::span<const ExpectedMember> expected) const noexcept {
        const auto& p = parsed.manifest;
        if (expected.size() != p.count)
            return false;
        for (std::size_t i = 0U; i < p.count; ++i)
            if (expected[i].path != p.entries[i].name() || expected[i].extent != p.entries[i].size)
                return false;
        return true;
    }
    [[nodiscard]] Status restore_all(raw::View archive, std::span<const raw::OutputMember> outputs) const noexcept {
        return raw::restore_all(archive, outputs) == raw::Status::ok ? Status::running : Status::wire;
    }
    [[nodiscard]] bool stopped() const noexcept {
        return false;
    }
};
}  // namespace detail

Status extract(Backend& backend, State& state, raw::View archive, std::span<const ExpectedMember> expected,
               const Parent& parent, std::string_view final_leaf) noexcept {
    return Controller(backend, state, parent, final_leaf).run(detail::RawCodec{}, archive, expected);
}
}  // namespace flitzzip::clean_raw_v1_extract
