#pragma once

// Original bounded native-shaped Windows admission records. No Windows ABI
// invocation, loader, file, token, process, effective ACL or user path access.
// Exact original neutral snapshot and stream/ACL/open witnesses are retained.
#include "flzip_user_root_win32_records.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace records = win32_records;

inline constexpr std::size_t device_units = 32U;
inline constexpr std::size_t volume_name_units = 479U;
inline constexpr std::size_t final_name_units = 512U;
inline constexpr std::size_t object_name_units = 64U;
inline constexpr std::size_t dos_mapping_bytes = 128U;
inline constexpr std::size_t file_name_bytes = 1024U;
inline constexpr std::size_t volume_fs_bytes = 32U;
inline constexpr std::size_t token_user_bytes = 512U;
inline constexpr std::size_t token_stats_bytes = 56U;
inline constexpr std::size_t sid_bytes = 68U;
inline constexpr std::size_t max_semantic_operations = 106079U;
inline constexpr std::size_t max_abi_operations = 3U * max_semantic_operations;
inline constexpr std::size_t max_native_owners = max_owners + 3U;
inline constexpr std::size_t backend_storage_cap = 184320U;
inline constexpr std::size_t native_slot_cap = 192U;
inline constexpr std::size_t scratch_cap = 73728U;
inline constexpr std::size_t max_hash_blocks_one_pass = 16456U;
// Separate complete-archive hash budget, not an enlargement of member limits.
inline constexpr std::size_t max_complete_archive_hash_blocks = (raw::max_complete + 9U + 63U) / 64U;
// Number of full-size chunks needed, not a generic hash-update call cap.
inline constexpr std::size_t max_complete_archive_hash_chunks =
    (raw::max_complete + scratch_bytes - 1U) / scratch_bytes;
static_assert(max_complete_archive_hash_blocks == 16678U && max_complete_archive_hash_chunks == 261U);
static_assert(device_units + volume_name_units + 1U == final_name_units && max_native_owners == 548U &&
              max_abi_operations == 318237U);

struct DeviceMapping {
    std::array<char16_t, device_units> text{};
    std::size_t length{};
    [[nodiscard]] std::u16string_view name() const& noexcept {
        return {text.data(), length <= text.size() ? length : 0U};
    }
    std::u16string_view name() const&& = delete;
};
struct DeviceResult {
    Outcome outcome{Outcome::unknown};
    DeviceMapping value{};
};
[[nodiscard]] DeviceResult decode_device_mapping(View allocation, std::uint32_t count,
                                                 std::uint32_t drive_type) noexcept;

// All three names are bounded per-call scratch only, not retained per node.
struct NamePlan {
    std::array<char16_t, volume_name_units + 1U> relative{};
    std::array<char16_t, final_name_units> normalized{};
    std::array<char16_t, object_name_units> object{};
    std::size_t relative_size{}, normalized_size{}, object_size{};
    [[nodiscard]] std::u16string_view relative_name() const& noexcept {
        return {relative.data(), relative_size <= relative.size() ? relative_size : 0U};
    }
    [[nodiscard]] std::u16string_view normalized_name() const& noexcept {
        return {normalized.data(), normalized_size <= normalized.size() ? normalized_size : 0U};
    }
    [[nodiscard]] std::u16string_view object_name() const& noexcept {
        return {object.data(), object_size <= object.size() ? object_size : 0U};
    }
    std::u16string_view relative_name() const&& = delete;
    std::u16string_view normalized_name() const&& = delete;
    std::u16string_view object_name() const&& = delete;
};
struct NameResult {
    Outcome outcome{Outcome::unknown};
    NamePlan names{};
};
[[nodiscard]] NameResult make_names(const Plan&, Index, const DeviceMapping&) noexcept;
// Read-only source path names. No destination/stage request can be formed.
[[nodiscard]] NameResult make_archive_names(const ArchivePathPlan&, Index, const DeviceMapping&) noexcept;
enum class Probe { final, staging };

// Own bounded description of exactly one prospective NtCreateFile call;
// no function address, raw native pointer or IO_STATUS_BLOCK is supplied here.
struct OpenRequest {
    std::uint64_t root_raw{};
    std::array<char16_t, object_name_units> object{};
    std::size_t object_size{};
    std::uint32_t desired_access{}, share{}, disposition{}, options{}, object_attributes{}, file_attributes{};
    std::uint16_t unicode_bytes{}, unicode_maximum{};
    bool allocation_null{}, security_null{}, qos_null{}, ea_null{};
    std::uint32_t ea_length{};
    [[nodiscard]] std::u16string_view name() const& noexcept {
        return {object.data(), object_size <= object.size() ? object_size : 0U};
    }
    std::u16string_view name() const&& = delete;
};
struct RequestResult {
    Outcome outcome{Outcome::unknown};
    OpenRequest request{};
};
[[nodiscard]] RequestResult make_node_request(const Plan&, Index, std::uint64_t parent_raw,
                                              const DeviceMapping&) noexcept;
[[nodiscard]] RequestResult make_probe_request(const Plan&, Probe, std::uint64_t destination_raw) noexcept;
[[nodiscard]] RequestResult make_archive_request(const ArchivePathPlan&, Index, std::uint64_t parent_raw,
                                                 const DeviceMapping&) noexcept;

// Conservative sign-clear, nonzero ordinary user-mode raw handle profile.
// A nominal native success with a contradictory raw value remains unknown.
[[nodiscard]] records::OpenShape recognize_native_open(records::OpenReceipt) noexcept;

enum class QueryKind { ordinary, directory_stream, regular_stream };
struct BoolResult {
    std::int32_t value{};
    std::uint32_t error{};
};
[[nodiscard]] Outcome recognize_query(BoolResult, QueryKind) noexcept;
[[nodiscard]] Outcome recognize_file_type(std::uint32_t) noexcept;

struct RecordView {
    BoolResult result{};
    View bytes{};
};
struct NodeWire {
    std::uint32_t file_type{};
    RecordView id{}, attr{}, basic{}, standard{}, filename{}, stream{}, case_sensitive{}, fs_name{}, acl{};
    View normalized_name{};
    std::uint32_t normalized_count{}, max_component{}, volume_flags{}, volume_serial32{}, acl_extent{};
};
struct MarkInput {
    Kind kind{Kind::drive};
    Access access{Access::ancestor};
    std::u16string_view relative_name{}, normalized_name{};
    Identity parent{};
    std::uint64_t volume{};
    View current_sid{};
    bool source_hold{};
};
// The caller separately owns every raw handle and proves its same-held
// parent/name/volume/share joins. This parser never obtains authority from
// a mark alone, and no caller view is retained.
[[nodiscard]] Observation decode_mark(const MarkInput&, const NodeWire&) noexcept;
// A fully validated oversized archive yields only a distinct resource
// refusal and an empty Mark. Its metadata-only observation is not data-read
// admission. The original member decoder remains capped at max_member.
struct ArchiveMarkObservation {
    Outcome outcome{Outcome::unknown};
    Mark mark{};
    bool resource_refused{};
};
[[nodiscard]] ArchiveMarkObservation decode_archive_mark(const MarkInput&, const NodeWire&) noexcept;

struct Sid {
    std::array<Byte, sid_bytes> bytes{};
    std::size_t length{};
    [[nodiscard]] View view() const& noexcept {
        return View(bytes).first(length <= bytes.size() ? length : 0U);
    }
    View view() const&& = delete;
    bool operator==(const Sid&) const = default;
};
struct TokenIdentity {
    Sid sid{};
    std::uint64_t token{}, authentication{}, modified{};
    bool operator==(const TokenIdentity&) const = default;
};
struct TokenResult {
    Outcome outcome{Outcome::unknown};
    TokenIdentity identity{};
};
// The supplied address is the base of an independently owned allocation in
// the future ABI bridge. This function checks offsets/ranges before reading
// the SID bytes, never converts the invented/raw number into a pointer.
[[nodiscard]] TokenResult decode_token(View user, std::uint64_t base_address, std::uint32_t returned_length,
                                       View statistics, std::uint32_t statistics_length) noexcept;
enum class ThreadTokenShape { absent, held_refuse, unknown };
[[nodiscard]] ThreadTokenShape recognize_thread_token(BoolResult result, std::uint64_t raw) noexcept;
[[nodiscard]] Outcome recognize_process_token(BoolResult result, std::uint64_t raw) noexcept;
[[nodiscard]] Outcome recognize_close(BoolResult) noexcept;

struct ReadInput {
    std::uint64_t expected_cursor{}, actual_before{}, actual_after{};
    std::size_t request{}, count{};
    BoolResult result{};
    bool eof{};
};
[[nodiscard]] Outcome admit_read(std::uint64_t expected_cursor, std::uint64_t actual_before,
                                 std::size_t request) noexcept;
[[nodiscard]] Read recognize_read(const ReadInput&) noexcept;
// Independent complete-archive read profile; EOF is one requested byte
// and zero returned bytes. No non-EOF request may cross the full-wire cap.
[[nodiscard]] Outcome admit_archive_read(std::uint64_t expected_cursor, std::uint64_t actual_before,
                                         std::size_t request, bool eof) noexcept;
[[nodiscard]] Read recognize_archive_read(const ReadInput&) noexcept;

enum class HashLife { empty, active, finished, retired };
class StreamHash final {
  public:
    StreamHash() = default;
    StreamHash(const StreamHash&) = delete;
    StreamHash& operator=(const StreamHash&) = delete;
    StreamHash(StreamHash&&) = delete;
    StreamHash& operator=(StreamHash&&) = delete;
    [[nodiscard]] HashLife life() const noexcept {
        return life_;
    }
    [[nodiscard]] std::size_t extent() const noexcept {
        return count_;
    }
    [[nodiscard]] std::size_t blocks() const noexcept {
        return blocks_;
    }
    [[nodiscard]] bool begin(std::size_t extent) noexcept;
    // Explicit separate bounded profile. Hashes bytes only, not archive admission.
    [[nodiscard]] bool begin_complete_archive(std::size_t extent) noexcept;
    [[nodiscard]] bool update(View) noexcept;
    [[nodiscard]] HashValue finish(bool known_eof) noexcept;
    [[nodiscard]] bool retire() noexcept;

  private:
    [[nodiscard]] bool start(std::size_t extent) noexcept;
    void block(std::span<const Byte, 64U>) noexcept;
    std::array<std::uint32_t, 8U> words_{};
    std::array<Byte, 64U> pending_{};
    std::size_t expected_{}, count_{}, used_{}, blocks_{};
    HashLife life_{HashLife::empty};
};
static_assert(sizeof(StreamHash) <= 256U);

}  // namespace flitzzip::clean_user_root_snapshot::native_adapter
