// Original in-memory directed event-trace contract for the real portable ArchiveReader.
// These synthetic callbacks are test-only, never an executable fallback. No OS, file,
// environment, process, entitlement or output operations are modeled as genuine.
#include "flzip_user_root_archive_reader.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace snap = flitzzip::clean_user_root_snapshot;
namespace native = snap::native_adapter;
namespace cli = flitzzip::clean_cli;
namespace raw = flitzzip::clean_raw_v1_multi;
using raw::Byte;
using snap::Outcome;
using snap::Output;
using snap::View;

std::string_view active_case = "fixture";
[[noreturn]] void fail(const char* what) {
    std::cerr << "archive reader fixture " << active_case << ": " << what << '\n';
    std::exit(1);
}
void need(bool good, const char* what) {
    if (!good)
        fail(what);
}
void put(Output out, std::size_t offset, std::size_t width, std::uint64_t value) {
    need(width <= 8U && offset <= out.size() && width <= out.size() - offset, "fixture bounded integer");
    for (std::size_t i = 0U; i < width; ++i)
        out[offset + i] = static_cast<Byte>((value >> (8U * i)) & 255U);
}
void wide(Output out, std::size_t at, std::u16string_view text) {
    need(at <= out.size() && text.size() <= (out.size() - at) / 2U, "fixture bounded UTF16");
    for (std::size_t i = 0U; i < text.size(); ++i)
        put(out, at + 2U * i, 2U, static_cast<std::uint16_t>(text[i]));
}
[[nodiscard]] unsigned nibble(char ch) {
    if (ch >= '0' && ch <= '9')
        return static_cast<unsigned>(ch - '0');
    if (ch >= 'a' && ch <= 'f')
        return static_cast<unsigned>(ch - 'a') + 10U;
    fail("fixture hex");
}
[[nodiscard]] std::vector<Byte> hex(std::string_view s) {
    need(s.size() % 2U == 0U, "fixture hex extent");
    std::vector<Byte> out(s.size() / 2U);
    for (std::size_t i = 0U; i < out.size(); ++i)
        out[i] = static_cast<Byte>(16U * nibble(s[2U * i]) + nibble(s[2U * i + 1U]));
    return out;
}
[[nodiscard]] bool zero(View bytes) {
    return std::all_of(bytes.begin(), bytes.end(), [](Byte b) { return b == Byte{}; });
}
void digest_is(View bytes, std::string_view expected) {
    native::StreamHash hash;
    need(hash.begin_complete_archive(bytes.size()), "fixture digest begin");
    for (std::size_t at = 0U; at < bytes.size();) {
        const auto count = std::min<std::size_t>(4096U, bytes.size() - at);
        need(hash.update(bytes.subspan(at, count)), "fixture digest update");
        at += count;
    }
    const auto value = hash.finish(true);
    const auto exact = hex(expected);
    need(value.outcome == Outcome::known_ok && exact.size() == value.digest.size() &&
             std::equal(exact.begin(), exact.end(), value.digest.begin()) && hash.retire(),
         "frozen digest");
}
[[nodiscard]] std::uint32_t crc(View bytes) {
    // Independent bitwise CRC-32 (no production CRC table or writer).
    std::uint32_t value = 0xffffffffU;
    for (const auto b : bytes) {
        value ^= std::to_integer<std::uint32_t>(b);
        for (unsigned k = 0U; k < 8U; ++k)
            value = (value >> 1U) ^ ((value & 1U) != 0U ? 0xedb88320U : 0U);
    }
    return value ^ 0xffffffffU;
}
enum class WireKind { empty, one, mutated, maximum };
[[nodiscard]] std::vector<Byte> make_wire(WireKind kind) {
    if (kind == WireKind::empty) {
        auto body = hex("53555a5001000000010000000100610000000000000000000000000000000000000000000000000000000000000000"
                        "0053555a460100000000000000000000003000000000000000");
        digest_is(body, "8acb9d349485edb82fda1963a84439ec75b66fd8ee0365e4d1f23383797383d6");
        return body;
    }
    if (kind != WireKind::maximum) {
        auto body = hex("41424353555a50010000000100000001006100030000000000000000000000000000000300000000000000480383a3"
                        "0100000000000300000000000000000000000300000053555a460100000003000000000000004200000000000000");
        digest_is(body, "4a74b79670da276607430598336d8c9cd3fdf7d4dec662749f6eeeb729e87ef0");
        if (kind == WireKind::mutated)
            body[0U] = static_cast<Byte>(0x58U);
        return body;
    }
    constexpr std::size_t member = 16384U, logical = 1048576U, index = 18764U;
    std::vector<Byte> body(1067364U);
    for (std::size_t j = 0U; j < 64U; ++j)
        for (std::size_t i = 0U; i < member; ++i)
            body[j * member + i] = static_cast<Byte>((i * 73U + j * 19U) % 256U);
    std::size_t at = logical;
    const auto emit = [&](std::uint64_t value, std::size_t width) {
        put(body, at, width, value);
        at += width;
    };
    const auto text = [&](std::string_view str) {
        for (const auto c : str)
            emit(static_cast<unsigned char>(c), 1U);
    };
    text("SUZP");
    emit(1U, 4U);
    emit(64U, 4U);
    for (std::size_t j = 0U; j < 64U; ++j) {
        std::string name = "x";
        name += static_cast<char>('0' + static_cast<int>(j / 10U));
        name += static_cast<char>('0' + static_cast<int>(j % 10U));
        name += std::string(60U, 'a') + "/" + std::string(63U, 'b') + "/" + std::string(63U, 'c') + "/" +
                std::string(48U, 'd');
        need(name.size() == 240U, "maximum name extent");
        emit(240U, 2U);
        text(name);
        emit(0U, 1U);
        emit(member, 8U);
        emit(j * member, 8U);
        emit(member, 8U);
        emit(crc(View(body).subspan(j * member, member)), 4U);
        emit(1U, 4U);
        emit(0U, 1U);
        emit(0U, 1U);
        emit(member, 4U);
        emit(0U, 8U);
        emit(member, 4U);
    }
    need(at == logical + index, "maximum index extent");
    text("SUZF");
    emit(1U, 4U);
    emit(logical, 8U);
    emit(index, 8U);
    need(at == body.size(), "maximum archive extent");
    digest_is(body, "979f2d656cabbc1fa7dd34ed64ea82447a6a5891f2ad55ee31f4cc4ca69e3da6");
    return body;
}
enum class Fault {
    none,
    resource,
    missing_file,
    duplicate_raw,
    pseudo_raw,
    reentrant_file_open,
    file_id_alias,
    bad_stream,
    first_read_unknown,
    first_read_partial,
    first_read_stop,
    second_read_change,
    close_unknown_1,
    close_unknown_2,
    close_unknown_3,
    close_unknown_4,
    token_change,
    map_change,
    thread_held_refuse,
    thread_unknown,
    process_pseudo_unknown,
    initial_map_known_absent,
    truncated_calls_storage,
    held_drive_id_contradiction,
    held_file_id_contradiction,
    resource_held_id_contradiction,
    held_token_id_contradiction,
    held_drive_type_char,
    held_file_type_pipe,
    resource_held_type_char,
    initial_drive_type_char,
    initial_file_type_pipe,
    pending_file_open,
    pending_read
};
enum class Event : unsigned {
    thread = 1U,
    thread_token,
    process,
    process_token,
    user,
    stats,
    map,
    drive,
    open,
    type,
    id,
    attrs,
    basic,
    standard,
    name,
    final,
    streams,
    sensitive,
    volume,
    begin,
    position,
    read,
    close
};
struct PathFixture {
    std::u16string root = u"Q:\\Input", leaf = u"archive.flzip";
    std::array<std::u16string, 18U> relative{}, normalized{}, object{};
    std::size_t count{};
    explicit PathFixture(bool maximum) {
        if (maximum) {
            root = u"Q:\\";
            for (std::size_t i = 0U; i < 15U; ++i)
                root += std::u16string(14U, u'a') + u"\\";
            root += std::u16string(12U, u'b');
            leaf = std::u16string(63U, u'c');
            need(root.size() == 240U, "maximum root extent");
        }
        relative[0U] = u"\\";
        object[0U] = u"\\??\\Q:\\";
        count = 1U;
        std::size_t from = 3U;
        while (from < root.size()) {
            const auto next = root.find(u'\\', from);
            const auto end = next == std::u16string::npos ? root.size() : next;
            need(count < relative.size() - 1U && end > from, "bounded fixture path");
            relative[count] = root.substr(2U, end - 2U);
            object[count] = root.substr(from, end - from);
            ++count;
            from = end == root.size() ? end : end + 1U;
        }
        relative[count] = root.substr(2U) + u"\\" + leaf;
        object[count] = leaf;
        ++count;
        need(count == (maximum ? 18U : 3U), "fixture path count");
        for (std::size_t i = 0U; i < count; ++i)
            normalized[i] = u"\\Device\\HarddiskVolume42" + relative[i];
    }
};

class FakeArchiveCalls final : public native::NativeCalls {
  public:
    FakeArchiveCalls(const PathFixture& path, View body, Fault fault, std::atomic_bool& stop)
        : path_(path), body_(body), fault_(fault), stop_(stop),
          extent_(fault == Fault::resource || fault == Fault::resource_held_id_contradiction ||
                          fault == Fault::resource_held_type_char
                      ? 1067365U
                      : body.size()) {}
    native::ArchiveReader* reader{};
    [[nodiscard]] View trace() const noexcept {
        return View(trace_).first(trace_size_);
    }
    [[nodiscard]] std::uint64_t current_thread() noexcept override {
        event(Event::thread, 0U);
        return max_raw - 1U;
    }
    [[nodiscard]] native::HandleResult thread_token(std::uint64_t pseudo, std::uint32_t access,
                                                    bool self) noexcept override {
        event(Event::thread_token, 0U);
        need(pseudo == max_raw - 1U && access == 8U && self && !thread_live_, "thread token request");
        if (fault_ == Fault::thread_held_refuse || fault_ == Fault::thread_unknown) {
            thread_live_ = true;
            return {{fault_ == Fault::thread_held_refuse ? 1 : 0, 0U}, 501U};
        }
        return {{0, 1008U}, 0U};
    }
    [[nodiscard]] std::uint64_t current_process() noexcept override {
        event(Event::process, 0U);
        return max_raw;
    }
    [[nodiscard]] native::HandleResult process_token(std::uint64_t pseudo, std::uint32_t access) noexcept override {
        event(Event::process_token, 0U);
        need(pseudo == max_raw && access == 8U && !process_live_, "process token request");
        if (fault_ == Fault::process_pseudo_unknown)
            return {{1, 0U}, max_raw - 1U};
        process_live_ = true;
        return {{1, 0U}, 500U};
    }
    [[nodiscard]] native::UserResult token_user(std::uint64_t h, Output out) noexcept override {
        event(Event::user, 0U);
        need(h == 500U && process_live_ && out.size() == 512U && zero(out), "token user owned zero buffer");
        constexpr std::array<Byte, 28U> sid{Byte{1}, Byte{5},  Byte{0}, Byte{0},    Byte{0}, Byte{0}, Byte{0},
                                            Byte{5}, Byte{21}, Byte{0}, Byte{0},    Byte{0}, Byte{1}, Byte{0},
                                            Byte{0}, Byte{0},  Byte{2}, Byte{0},    Byte{0}, Byte{0}, Byte{3},
                                            Byte{0}, Byte{0},  Byte{0}, Byte{0xe9}, Byte{3}, Byte{0}, Byte{0}};
        put(out, 0U, 8U, 0x1010U);
        std::copy(sid.begin(), sid.end(), out.begin() + 16);
        return {{1, 0U}, 44U, 0x1000U};
    }
    [[nodiscard]] native::ExtentResult token_statistics(std::uint64_t h, Output out) noexcept override {
        event(Event::stats, 0U);
        need(h == 500U && process_live_ && out.size() == 56U && zero(out), "token stats owned zero buffer");
        ++stats_;
        put(out, 0U, 8U, fault_ == Fault::held_token_id_contradiction && stats_ == 2U ? 4U : 1U);
        put(out, 8U, 8U, 2U);
        put(out, 24U, 4U, 1U);
        put(out, 48U, 8U, fault_ == Fault::token_change && stats_ == 2U ? 4U : 3U);
        return {{1, 0U}, 56U};
    }
    [[nodiscard]] native::CountResult dos_device(char drive, Output out) noexcept override {
        event(Event::map, 0U);
        need(drive == 'Q' && out.size() == native::dos_mapping_bytes && zero(out), "map request");
        ++maps_;
        if (fault_ == Fault::initial_map_known_absent && maps_ == 1U)
            return {0U, 2U};
        const std::u16string_view name =
            fault_ == Fault::map_change && maps_ == 2U ? u"\\Device\\HarddiskVolume43" : u"\\Device\\HarddiskVolume42";
        wide(out, 0U, name);
        return {static_cast<std::uint32_t>(name.size() + 2U), 0U};
    }
    [[nodiscard]] std::uint32_t drive_type(char drive) noexcept override {
        event(Event::drive, 0U);
        need(drive == 'Q', "drive request");
        return 3U;
    }
    [[nodiscard]] native::records::OpenReceipt open(const native::OpenRequest& r) noexcept override {
        const auto i = next_open_++;
        need(i < path_.count && !live_[i], "one open per fixed node");
        event(Event::open, i + 1U);
        need((i == 0U ? r.root_raw == 0U : r.root_raw == handle(i - 1U) && live_[i - 1U]) &&
                 r.name() == path_.object[i] && r.object_size < r.object.size() && r.object[r.object_size] == 0 &&
                 r.desired_access == (directory(i) ? 0x001000a1U : 0x00100081U) && r.share == 1U &&
                 r.disposition == 1U && r.options == 0x00200020U && r.object_attributes == 0U &&
                 r.file_attributes == 0U && r.unicode_bytes == 2U * r.object_size &&
                 r.unicode_maximum == r.unicode_bytes + 2U && r.allocation_null && r.security_null && r.qos_null &&
                 r.ea_null && r.ea_length == 0U,
             "exact read-only open request");
        if (!directory(i)) {
            if (fault_ == Fault::missing_file)
                return {0xc0000034U, 0xffffffffU, max_raw, 0U};
            if (fault_ == Fault::duplicate_raw)
                return {0U, 0U, 1U, handle(i - 1U)};
            if (fault_ == Fault::pseudo_raw)
                return {0U, 0U, 1U, max_raw};
            // Deliberately unobserved output sentinels, not a raw observation.
            if (fault_ == Fault::pending_file_open)
                return {259U, std::numeric_limits<std::uint32_t>::max(), max_raw, max_raw};
        }
        live_[i] = true;
        if (!directory(i) && fault_ == Fault::reentrant_file_open) {
            need(reader != nullptr, "reentry pointer");
            const auto before = trace_size_;
            need(reader->archive_check(1U, extent_) == Outcome::unknown && trace_size_ == before, "reentry sticky");
        }
        return {0U, 0U, 1U, handle(i)};
    }
    [[nodiscard]] std::uint32_t file_type(std::uint64_t h) noexcept override {
        const auto i = node(h);
        event(Event::type, i + 1U);
        ++type_calls_[i];
        if ((fault_ == Fault::held_drive_type_char && i == 0U && type_calls_[i] == 2U) ||
            (fault_ == Fault::resource_held_type_char && !directory(i) && type_calls_[i] == 2U) ||
            (fault_ == Fault::initial_drive_type_char && i == 0U && type_calls_[i] == 1U))
            return 2U;
        if ((fault_ == Fault::held_file_type_pipe && !directory(i) && type_calls_[i] == 2U) ||
            (fault_ == Fault::initial_file_type_pipe && !directory(i) && type_calls_[i] == 1U))
            return 3U;
        return 1U;
    }
    [[nodiscard]] native::BoolResult file_info(std::uint64_t h, native::FileInfo f, Output out) noexcept override {
        const auto i = node(h);
        need(zero(out), "metadata scratch zero");
        const auto extent = directory(i) ? 0U : extent_;
        const auto attributes = directory(i) ? 16U : 32U;
        switch (f) {
        case native::FileInfo::identity: {
            event(Event::id, i + 1U);
            need(out.size() == 24U, "FileID extent");
            ++id_calls_[i];
            const bool contradictory =
                id_calls_[i] == 2U &&
                ((fault_ == Fault::held_drive_id_contradiction && i == 0U) ||
                 ((fault_ == Fault::held_file_id_contradiction || fault_ == Fault::resource_held_id_contradiction) &&
                  !directory(i)));
            const auto identity = contradictory ? 1000U + i : fault_ == Fault::file_id_alias && !directory(i) ? 0U : i;
            put(out, 0U, 8U, 0x1122334455667788ULL);
            put(out, 8U, 8U, 0x100U + identity);
            put(out, 16U, 8U, 0x200U + identity);
            break;
        }
        case native::FileInfo::attributes:
            event(Event::attrs, i + 1U);
            need(out.size() == 8U, "attribute extent");
            put(out, 0U, 4U, attributes);
            break;
        case native::FileInfo::basic:
            event(Event::basic, i + 1U);
            need(out.size() == 40U, "basic extent");
            put(out, 0U, 8U, 1000U + i);
            put(out, 16U, 8U, 3000U + i);
            put(out, 24U, 8U, 4000U + i);
            put(out, 32U, 4U, attributes);
            break;
        case native::FileInfo::standard:
            event(Event::standard, i + 1U);
            need(out.size() == 24U, "standard extent");
            put(out, 0U, 8U, extent);
            put(out, 8U, 8U, extent);
            put(out, 16U, 4U, 1U);
            put(out, 21U, 1U, directory(i) ? 1U : 0U);
            break;
        case native::FileInfo::name:
            event(Event::name, i + 1U);
            need(out.size() == native::file_name_bytes, "relative name extent");
            put(out, 0U, 4U, path_.relative[i].size() * 2U);
            wide(out, 4U, path_.relative[i]);
            break;
        case native::FileInfo::streams:
            event(Event::streams, i + 1U);
            need(out.size() == native::records::stream_buffer_bytes, "stream extent");
            if (directory(i))
                return {0, 38U};
            if (fault_ == Fault::bad_stream)
                put(out, 0U, 4U, 40U);
            put(out, 4U, 4U, 14U);
            put(out, 8U, 8U, extent);
            put(out, 16U, 8U, extent);
            wide(out, 24U, u"::$DATA");
            break;
        case native::FileInfo::case_sensitive:
            event(Event::sensitive, i + 1U);
            need(directory(i) && out.size() == 4U, "directory case extent");
            break;
        }
        return {1, 0U};
    }
    [[nodiscard]] native::CountResult final_name(std::uint64_t h, std::uint32_t flags, Output out) noexcept override {
        const auto i = node(h);
        event(Event::final, i + 1U);
        need(flags == 2U && out.size() == native::final_name_units * 2U && zero(out), "normalized name request");
        wide(out, 0U, path_.normalized[i]);
        return {static_cast<std::uint32_t>(path_.normalized[i].size()), 0U};
    }
    [[nodiscard]] native::VolumeResult volume(std::uint64_t h, Output out) noexcept override {
        event(Event::volume, node(h) + 1U);
        need(out.size() == native::volume_fs_bytes && zero(out), "volume name extent");
        wide(out, 0U, u"NTFS");
        return {{1, 0U}, 255U, 262286U, 2712847316U};
    }
    [[nodiscard]] native::ExtentResult owner_dacl(std::uint64_t, std::uint32_t, Output) noexcept override {
        fail("unexpected writable-destination ACL callback");
    }
    [[nodiscard]] native::PositionResult position(std::uint64_t h, std::int64_t distance,
                                                  std::uint32_t method) noexcept override {
        const auto i = node(h);
        need(!directory(i) && distance == 0 && (method == 0U || method == 1U), "archive position request");
        event(method == 0U ? Event::begin : Event::position, i + 1U);
        if (method == 0U) {
            cursor_ = 0U;
            ++passes_;
            need(passes_ <= 2U, "two complete passes only");
        }
        return {{1, 0U}, static_cast<std::int64_t>(cursor_)};
    }
    [[nodiscard]] native::ExtentResult read_file(std::uint64_t h, Output out) noexcept override {
        const auto i = node(h);
        event(Event::read, i + 1U);
        need(!directory(i) && fault_ != Fault::resource && fault_ != Fault::resource_held_id_contradiction &&
                 fault_ != Fault::resource_held_type_char && passes_ >= 1U && cursor_ <= body_.size() && zero(out) &&
                 out.size() == (cursor_ == body_.size() ? 1U : std::min<std::size_t>(4096U, body_.size() - cursor_)),
             "bounded archive read");
        if (passes_ == 1U && cursor_ == 0U && fault_ == Fault::first_read_unknown)
            return {{2, 0U}, 0U};
        if (passes_ == 1U && cursor_ == 0U && fault_ == Fault::pending_read)
            return {{0, 997U}, std::numeric_limits<std::uint32_t>::max()};
        auto count = cursor_ == body_.size() ? 0U : out.size();
        if (passes_ == 1U && cursor_ == 0U && fault_ == Fault::first_read_partial)
            --count;
        std::copy_n(body_.data() + cursor_, count, out.data());
        if (passes_ == 2U && cursor_ == 0U && fault_ == Fault::second_read_change) {
            need(count != 0U, "second pass mutation location");
            out[0U] ^= Byte{1};
        }
        if (passes_ == 1U && cursor_ == 0U && fault_ == Fault::first_read_stop)
            stop_.store(true, std::memory_order_relaxed);
        cursor_ += count;
        return {{1, 0U}, static_cast<std::uint32_t>(count)};
    }
    [[nodiscard]] native::BoolResult close(std::uint64_t h) noexcept override {
        ++closes_;
        if (h == 501U) {
            need(thread_live_ && closes_ == 1U, "held transient thread close");
            event(Event::close, 254U);
            thread_live_ = false;
            return {1, 0U};
        }
        if (h == 500U) {
            need(process_live_ && std::none_of(live_.begin(), live_.end(), [](bool v) { return v; }),
                 "process closes after every node");
            event(Event::close, 0U);
            if (unknown_close())
                return {0, 6U};
            process_live_ = false;
            return {1, 0U};
        }
        const auto i = node(h);
        for (std::size_t j = i + 1U; j < live_.size(); ++j)
            need(!live_[j], "strict reverse node close");
        event(Event::close, i + 1U);
        if (unknown_close())
            return {0, 6U};
        live_[i] = false;
        return {1, 0U};
    }
    [[nodiscard]] bool all_known_closed() const noexcept {
        return !process_live_ && !thread_live_ && std::none_of(live_.begin(), live_.end(), [](bool v) { return v; });
    }

  private:
    static constexpr auto max_raw = std::numeric_limits<std::uint64_t>::max();
    const PathFixture& path_;
    View body_;
    const Fault fault_;
    std::atomic_bool& stop_;
    const std::uint64_t extent_;
    std::array<bool, 18U> live_{};
    std::array<std::size_t, 18U> id_calls_{}, type_calls_{};
    bool process_live_{}, thread_live_{};
    std::size_t next_open_{}, stats_{}, maps_{}, passes_{}, cursor_{}, closes_{}, trace_size_{};
    std::array<Byte, 2U * (4096U + 20U)> trace_{};
    [[nodiscard]] static std::uint64_t handle(std::size_t i) noexcept {
        return 100U + i;
    }
    [[nodiscard]] bool directory(std::size_t i) const noexcept {
        return i + 1U < path_.count;
    }
    [[nodiscard]] std::size_t node(std::uint64_t h) const {
        need(h >= 100U && h - 100U < path_.count, "bounded node raw");
        const auto i = static_cast<std::size_t>(h - 100U);
        need(live_[i], "only live held node callbacks");
        return i;
    }
    void event(Event op, std::size_t subject) {
        need(subject <= 254U && trace_size_ <= trace_.size() - 2U, "bounded trace");
        trace_[trace_size_++] = static_cast<Byte>(op);
        trace_[trace_size_++] = static_cast<Byte>(subject);
    }
    [[nodiscard]] bool unknown_close() const noexcept {
        return (fault_ == Fault::close_unknown_1 && closes_ == 1U) ||
               (fault_ == Fault::close_unknown_2 && closes_ == 2U) ||
               (fault_ == Fault::close_unknown_3 && closes_ == 3U) ||
               (fault_ == Fault::close_unknown_4 && closes_ == 4U);
    }
};
struct Case {
    const char* name;
    Fault fault;
    WireKind kind;
    bool list;
    std::size_t normal, cleanup;
    unsigned code;
    cli::Reason why;
    std::size_t live, uncertain;
    bool resource;
    native::ArchivePhase phase;
    const char* sha;
};
constexpr std::array<Case, 39U> cases{{
    {"empty-verify", Fault::none, WireKind::empty, false, 365U, 4U, 0U, cli::Reason::verified, 0U, 0U, false,
     native::ArchivePhase::retired, "3b02e2bbf8cecff3e8d1ca32fe81e12a934450321f9dcee855bf9ffdaf667164"},
    {"one-verify", Fault::none, WireKind::one, false, 365U, 4U, 0U, cli::Reason::verified, 0U, 0U, false,
     native::ArchivePhase::retired, "3b02e2bbf8cecff3e8d1ca32fe81e12a934450321f9dcee855bf9ffdaf667164"},
    {"one-list", Fault::none, WireKind::one, true, 365U, 4U, 0U, cli::Reason::metadata_only, 0U, 0U, false,
     native::ArchivePhase::retired, "3b02e2bbf8cecff3e8d1ca32fe81e12a934450321f9dcee855bf9ffdaf667164"},
    {"mutated-list", Fault::none, WireKind::mutated, true, 365U, 4U, 0U, cli::Reason::metadata_only, 0U, 0U, false,
     native::ArchivePhase::retired, "3b02e2bbf8cecff3e8d1ca32fe81e12a934450321f9dcee855bf9ffdaf667164"},
    {"mutated-verify", Fault::none, WireKind::mutated, false, 365U, 4U, 4U, cli::Reason::integrity, 0U, 0U, false,
     native::ArchivePhase::retired, "3b02e2bbf8cecff3e8d1ca32fe81e12a934450321f9dcee855bf9ffdaf667164"},
    {"max-path-max-verify", Fault::none, WireKind::maximum, false, 3410U, 19U, 0U, cli::Reason::verified, 0U, 0U, false,
     native::ArchivePhase::retired, "799351805a5ae1e25d733936ec4a752271ddaf0d198c4dbf7c8aa78366045aca"},
    {"resource", Fault::resource, WireKind::one, false, 183U, 4U, 8U, cli::Reason::resource_refused, 0U, 0U, true,
     native::ArchivePhase::retired, "6383115c17b89966d883b042326c7e303e17d36057b0fb6c1cd66a649c2db618"},
    {"missing-file", Fault::missing_file, WireKind::one, false, 123U, 3U, 5U, cli::Reason::known_abort, 0U, 0U, false,
     native::ArchivePhase::retired, "fea28d2dd1e7c1a90331ce265e85cf13ab2be2e293ef11420c87e0733f151e9f"},
    {"duplicate-raw", Fault::duplicate_raw, WireKind::one, false, 113U, 0U, 79U, cli::Reason::unknown, 4U, 1U, false,
     native::ArchivePhase::unknown, "c01e7cd6a4836831498af9f30219b4c128ffc3c62948dfb9ab3b75fa57b7ff55"},
    {"pseudo-raw", Fault::pseudo_raw, WireKind::one, false, 113U, 0U, 79U, cli::Reason::unknown, 4U, 1U, false,
     native::ArchivePhase::unknown, "c01e7cd6a4836831498af9f30219b4c128ffc3c62948dfb9ab3b75fa57b7ff55"},
    {"reentrant-file-open", Fault::reentrant_file_open, WireKind::one, false, 113U, 0U, 79U, cli::Reason::unknown, 4U,
     1U, false, native::ArchivePhase::unknown, "c01e7cd6a4836831498af9f30219b4c128ffc3c62948dfb9ab3b75fa57b7ff55"},
    {"file-id-alias", Fault::file_id_alias, WireKind::one, false, 132U, 4U, 5U, cli::Reason::known_abort, 0U, 0U, false,
     native::ArchivePhase::retired, "1f6dc5fa8bad5372db57cbbd887127734b271fb7d7e416ff1ddbbe335bf158e9"},
    {"bad-stream", Fault::bad_stream, WireKind::one, false, 132U, 4U, 5U, cli::Reason::known_abort, 0U, 0U, false,
     native::ArchivePhase::retired, "1f6dc5fa8bad5372db57cbbd887127734b271fb7d7e416ff1ddbbe335bf158e9"},
    {"first-read-unknown", Fault::first_read_unknown, WireKind::one, false, 231U, 0U, 79U, cli::Reason::unknown, 4U, 1U,
     false, native::ArchivePhase::unknown, "ffece4f6b4ac4fd527df35f2aba70d9081227d5364f24e44b808f59552b88f60"},
    {"first-read-partial", Fault::first_read_partial, WireKind::one, false, 232U, 4U, 5U, cli::Reason::known_abort, 0U,
     0U, false, native::ArchivePhase::retired, "6631b5360daf64f2cf482ea3a2cecaecb55e7b3c622d253b943f62c03b39a9ec"},
    {"first-read-stop", Fault::first_read_stop, WireKind::one, false, 231U, 4U, 5U, cli::Reason::known_abort, 0U, 0U,
     false, native::ArchivePhase::retired, "af71457785b9a8ea54b213b5fbca056c2a806ae8a1b2ca2b94f1e9f7be653292"},
    {"second-read-change", Fault::second_read_change, WireKind::one, false, 321U, 4U, 4U, cli::Reason::integrity, 0U,
     0U, false, native::ArchivePhase::retired, "7145c6b19cd03d4c2676c19bdb69a2bf46d59dc1d7e16a2c8ce25f7d0f7652e3"},
    {"close-unknown-1", Fault::close_unknown_1, WireKind::one, false, 365U, 1U, 79U, cli::Reason::unknown, 4U, 1U,
     false, native::ArchivePhase::unknown, "78fdfe95a250710ea349ad225cdbbb931906e8a5566301bc6c64393e1d9f4b99"},
    {"close-unknown-2", Fault::close_unknown_2, WireKind::one, false, 365U, 2U, 79U, cli::Reason::unknown, 3U, 1U,
     false, native::ArchivePhase::unknown, "1c0b779d40041162deff2a7f56983c9543161bfddf91ee7a2604f9d2047937d9"},
    {"close-unknown-3", Fault::close_unknown_3, WireKind::one, false, 365U, 3U, 79U, cli::Reason::unknown, 2U, 1U,
     false, native::ArchivePhase::unknown, "a4a76d4c4edfb07041e0f7c662c1b301ea53cafe2141caf748f3237a4ca47296"},
    {"close-unknown-4", Fault::close_unknown_4, WireKind::one, false, 365U, 4U, 79U, cli::Reason::unknown, 1U, 1U,
     false, native::ArchivePhase::unknown, "3b02e2bbf8cecff3e8d1ca32fe81e12a934450321f9dcee855bf9ffdaf667164"},
    {"token-change", Fault::token_change, WireKind::one, false, 12U, 1U, 5U, cli::Reason::known_abort, 0U, 0U, false,
     native::ArchivePhase::retired, "a2f53803950387e7c8ca9190689532a0191510cd417afbbc4159405d96c6e874"},
    {"map-change", Fault::map_change, WireKind::one, false, 14U, 1U, 5U, cli::Reason::known_abort, 0U, 0U, false,
     native::ArchivePhase::retired, "f723f764114e5e015de0817e0bdb15f7498cbb91e5af8e1d15c07f2b86099740"},
    {"thread-held-refuse", Fault::thread_held_refuse, WireKind::one, false, 2U, 1U, 5U, cli::Reason::known_abort, 0U,
     0U, false, native::ArchivePhase::retired, "6759803d747204e8c08867483b27a407f6c2955c274a741bb989756a69052aa8"},
    {"thread-unknown", Fault::thread_unknown, WireKind::one, false, 2U, 0U, 79U, cli::Reason::unknown, 1U, 1U, false,
     native::ArchivePhase::unknown, "7b11c1133330cd161071bf23a0c9b6ce5320a8f3a0f83620035a72be46df4104"},
    {"process-pseudo-unknown", Fault::process_pseudo_unknown, WireKind::one, false, 4U, 0U, 79U, cli::Reason::unknown,
     1U, 1U, false, native::ArchivePhase::unknown, "ea99f710d9d0b8ba192295c969a63ed7ce8fc5743da20d2057fa2b6d2c404bfb"},
    {"initial-map-known-absent", Fault::initial_map_known_absent, WireKind::one, false, 7U, 1U, 5U,
     cli::Reason::known_abort, 0U, 0U, false, native::ArchivePhase::retired,
     "d8de37d519b388739f5a9e9fb3c4fad81a096237af2c3efcfa36aa5c6d7b4e6a"},
    {"truncated-calls-storage", Fault::truncated_calls_storage, WireKind::one, false, 0U, 0U, 79U, cli::Reason::unknown,
     0U, 0U, false, native::ArchivePhase::unused, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {"held-drive-id-contradiction", Fault::held_drive_id_contradiction, WireKind::one, false, 45U, 0U, 79U,
     cli::Reason::unknown, 2U, 1U, false, native::ArchivePhase::unknown,
     "bb02bd18592a30762787fa472e1104d2fde7221766cba0d48510a74995bfdfc6"},
    {"held-file-id-contradiction", Fault::held_file_id_contradiction, WireKind::one, false, 176U, 0U, 79U,
     cli::Reason::unknown, 4U, 1U, false, native::ArchivePhase::unknown,
     "2ce8059edcb178411ee1d4af8a3b1671e98b60fc517c7c1ba13165453eb7b534"},
    {"resource-held-id-contradiction", Fault::resource_held_id_contradiction, WireKind::one, false, 162U, 0U, 79U,
     cli::Reason::unknown, 4U, 1U, false, native::ArchivePhase::unknown,
     "fbd4e246e1ce2254ebb9d588c12709c4a8ba7f68ab3419c104f0454e4621c630"},
    {"held-token-id-contradiction", Fault::held_token_id_contradiction, WireKind::one, false, 12U, 0U, 79U,
     cli::Reason::unknown, 1U, 1U, false, native::ArchivePhase::unknown,
     "eeb6b4b9c7faa76157d06f1159f577f5bede84bb5ec40809c81f74ba7e60c9ca"},
    {"held-drive-type-char", Fault::held_drive_type_char, WireKind::one, false, 44U, 0U, 79U, cli::Reason::unknown, 2U,
     1U, false, native::ArchivePhase::unknown, "7a5ea91e77dd484c9227754c2ea117234a0f60dad21b48644127e88eaf118e8b"},
    {"held-file-type-pipe", Fault::held_file_type_pipe, WireKind::one, false, 175U, 0U, 79U, cli::Reason::unknown, 4U,
     1U, false, native::ArchivePhase::unknown, "b6d467f7ff78ac9617c6b3269fc61f2d2ec4d7c5871641cbb096cc9a6a5c014a"},
    {"resource-held-type-char", Fault::resource_held_type_char, WireKind::one, false, 161U, 0U, 79U,
     cli::Reason::unknown, 4U, 1U, false, native::ArchivePhase::unknown,
     "a20079f337a6ab5c9904866f28bf74c15f1dc22de132b675449cd9815502b20a"},
    {"initial-drive-type-char", Fault::initial_drive_type_char, WireKind::one, false, 20U, 2U, 5U,
     cli::Reason::known_abort, 0U, 0U, false, native::ArchivePhase::retired,
     "4e586c9faf9f3182f74485bd59642546f35fd2ffab5fff1570675146a7fb9f6f"},
    {"initial-file-type-pipe", Fault::initial_file_type_pipe, WireKind::one, false, 124U, 4U, 5U,
     cli::Reason::known_abort, 0U, 0U, false, native::ArchivePhase::retired,
     "3f0e34851897c279cfac16e13279cb982fb1df1af5e9d04a32e37ce11f1da094"},
    {"pending-file-open", Fault::pending_file_open, WireKind::one, false, 113U, 0U, 79U, cli::Reason::unknown, 4U, 1U,
     false, native::ArchivePhase::unknown, "c01e7cd6a4836831498af9f30219b4c128ffc3c62948dfb9ab3b75fa57b7ff55"},
    {"pending-read", Fault::pending_read, WireKind::one, false, 231U, 0U, 79U, cli::Reason::unknown, 4U, 1U, false,
     native::ArchivePhase::unknown, "ffece4f6b4ac4fd527df35f2aba70d9081227d5364f24e44b808f59552b88f60"},
}};
void run(const Case& c) {
    active_case = c.name;
    const auto wire = make_wire(c.kind);
    const PathFixture path(c.kind == WireKind::maximum);
    std::atomic_bool stop{false};
    FakeArchiveCalls calls(path, wire, c.fault, stop);
    const auto calls_bytes = std::as_bytes(std::span{&calls, 1U});
    native::ArchiveReader reader(calls, c.fault == Fault::truncated_calls_storage ? calls_bytes.first(1U) : calls_bytes,
                                 stop);
    calls.reader = &reader;
    cli::CommandPlan plan;
    cli::State state;
    const std::array<std::u16string_view, 5U> args{c.list ? u"list" : u"verify", u"--archive-root", path.root,
                                                   u"--archive-leaf", path.leaf};
    need(cli::parse(args, plan, stop) == cli::ParseStatus::ok, "read-only command lexical admission");
    const auto storage = std::as_bytes(std::span{&reader, 1U});
    const auto result = cli::dispatch(plan, reader, storage, state, stop);
    const auto seen = reader.observation();
    if (!(result.code == c.code && result.reason == c.why && result.publication == cli::Publication::not_published &&
          seen.phase == c.phase && seen.normal_calls == c.normal && seen.cleanup_calls == c.cleanup &&
          seen.live_raw == c.live && seen.uncertain_raw == c.uncertain && seen.resource_refused == c.resource &&
          seen.sticky_unknown == (c.phase == native::ArchivePhase::unknown))) {
        // Typed synthetic-only diagnostic, no raw owner, path, body or trace emission.
        std::cerr << "code=" << result.code << '/' << c.code << " reason=" << static_cast<unsigned>(result.reason)
                  << '/' << static_cast<unsigned>(c.why) << " phase=" << static_cast<unsigned>(seen.phase) << '/'
                  << static_cast<unsigned>(c.phase) << " normal=" << seen.normal_calls << '/' << c.normal
                  << " cleanup=" << seen.cleanup_calls << '/' << c.cleanup << " live=" << seen.live_raw << '/' << c.live
                  << " uncertain=" << seen.uncertain_raw << '/' << c.uncertain << " sticky=" << seen.sticky_unknown
                  << " resource=" << seen.resource_refused << '\n';
        fail("frozen typed terminal receipt");
    }
    need(calls.trace().size() == 2U * (c.normal + c.cleanup), "frozen exact trace extent");
    digest_is(calls.trace(), c.sha);
    if (c.code != 79U) {
        need(calls.all_known_closed() && state.retained_bytes() == 0U &&
                 (state.archive_life() == snap::Life::empty || state.archive_life() == snap::Life::closed),
             "known no retained archive storage");
    } else {
        need(state.archive_life() == snap::Life::unknown && state.listing().empty(), "unknown no exposed listing");
    }
    if (c.code == 0U) {
        need(result.members == (c.kind == WireKind::maximum ? 64U : 1U) &&
                 result.logical == (c.kind == WireKind::maximum ? 1048576U
                                    : c.kind == WireKind::empty ? 0U
                                                                : 3U),
             "exact successful manifest aggregate");
        need(state.listing().size() == (c.list ? 1U : 0U), "only successful list exposes rows");
    }
    const auto repeated = cli::dispatch(plan, reader, storage, state, stop);
    const auto after = reader.observation();
    need(repeated.code == result.code && repeated.reason == result.reason &&
             repeated.publication == result.publication && repeated.members == result.members &&
             repeated.logical == result.logical && after.phase == seen.phase &&
             after.normal_calls == seen.normal_calls && after.cleanup_calls == seen.cleanup_calls &&
             after.live_raw == seen.live_raw && after.uncertain_raw == seen.uncertain_raw &&
             after.sticky_unknown == seen.sticky_unknown && after.resource_refused == seen.resource_refused &&
             calls.trace().size() == 2U * (c.normal + c.cleanup),
         "single-use repeat with no callback");
    digest_is(calls.trace(), c.sha);
    // All owners in this test are invented integers, never native resources.
    // Unknown test lifetimes end naturally; no synthetic cleanup is invoked.
}
}  // namespace

int main() {
    std::size_t normal = 0U, cleanup = 0U, maximum = 0U;
    for (const auto& c : cases) {
        run(c);
        normal += c.normal;
        cleanup += c.cleanup;
        maximum = std::max(maximum, c.normal);
    }
    need(normal == 9923U && cleanup == 86U && maximum == 3410U, "frozen whole event aggregate");
    std::cout << "ZIP_REAL_READONLY_ARCHIVE_READER_R0d PASS cases=39 normal=9923 cleanup=86 traceBytes=20018 "
                 "maxNormal=3410 native=NO user=NO output=NO\n";
    return 0;
}
