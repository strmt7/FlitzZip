#include "flzip_raw_create_controller.hpp"

namespace flitzzip::clean_raw_v1_create {
namespace detail {
struct RawCodec {
    [[nodiscard]] detail::Packed pack(std::span<const raw::InputMember> input) const noexcept {
        auto packed = raw::pack(input);
        return {detail::shape_status(packed.status), std::move(packed.archive)};
    }
    [[nodiscard]] Status matches(raw::View archive, std::span<const SourceRecord> expected,
                                 std::size_t logical) const noexcept {
        const auto meta = raw::inspect_metadata(archive);
        if (meta.status != raw::Status::ok || meta.manifest.count != expected.size() ||
            meta.manifest.logical != logical)
            return Status::wire;
        for (std::size_t i = 0U; i < expected.size(); ++i) {
            const auto& got = meta.manifest.entries[i];
            if (got.name() != expected[i].name() || got.offset != expected[i].offset || got.size != expected[i].extent)
                return Status::wire;
        }
        return Status::running;
    }
    [[nodiscard]] Status verify_all(raw::View archive) const noexcept {
        return raw::verify_all(archive) == raw::Status::ok ? Status::running : Status::wire;
    }
    [[nodiscard]] Status restore_all(raw::View archive, std::span<const raw::OutputMember> outputs) const noexcept {
        return raw::restore_all(archive, outputs) == raw::Status::ok ? Status::running : Status::wire;
    }
    [[nodiscard]] Status restore_member(raw::View archive, std::string_view path, std::size_t extent,
                                        raw::Output output) const noexcept {
        return raw::restore_member(archive, path, extent, output) == raw::Status::ok ? Status::running : Status::wire;
    }
    [[nodiscard]] bool stopped() const noexcept {
        return false;
    }
};
}  // namespace detail

Status create(Backend& backend, State& state, std::span<const ExpectedSource> expected, const Parent& source,
              const Parent& destination, std::string_view final_leaf) noexcept {
    return Controller(backend, state).run(detail::RawCodec{}, expected, source, destination, final_leaf);
}
}  // namespace flitzzip::clean_raw_v1_create
