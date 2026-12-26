#pragma once

#include "core/progress.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <filesystem>
#include <string>
#include <string_view>

namespace flitzzip {

// Purpose: Hash an immutable in-memory snapshot without reading a pathname again.
// Inputs: Borrowed bytes remain stable until return; empty input is valid.
// Outputs: Returns lowercase SHA-256 or throws ArchiveError on provider failure.
std::string sha256_bytes(std::span<const std::byte> bytes);

#if defined(_WIN32) && defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) && FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
// Distinct test-only checked stream for bounded publication. No caller raw
// native handles, arbitrary providers, fallback or old SHA-256 changes.
inline constexpr std::size_t kCheckedSha256Window = 65536U;
inline constexpr std::uint64_t kCheckedSha256Maximum = 16777216U;
using CheckedSha256Digest = std::array<std::byte, 32U>;
class CheckedSha256Stream final {
  public:
    explicit CheckedSha256Stream(std::uint64_t expected);
    CheckedSha256Stream(const CheckedSha256Stream&) = delete;
    CheckedSha256Stream& operator=(const CheckedSha256Stream&) = delete;
    ~CheckedSha256Stream() noexcept;
    void append(std::span<const std::byte> bytes);
    [[nodiscard]] CheckedSha256Digest finish();

  private:
    enum class ExtentKind { Nonempty, EmptyOnly };
    CheckedSha256Stream(std::uint64_t expected, ExtentKind kind);
    friend CheckedSha256Digest checked_empty_sha256();
    [[nodiscard]] bool retire() noexcept;
    [[noreturn]] void fail(const char* reason);
    std::uint64_t expected_{}, seen_{};
    void* hash_{};
};
[[nodiscard]] CheckedSha256Digest checked_sha256_bytes(std::span<const std::byte> bytes);
// Distinct candidate-only fixed empty digest. The nonempty constructor and
// borrowed bytes helper continue to reject zero extent.
[[nodiscard]] CheckedSha256Digest checked_empty_sha256();
#endif

enum class IntegrityMode {
    Disabled,
    Sha256,
};

struct IntegrityResult {
    bool attempted = false;
    std::string algorithm;
    std::string target;
    std::string hex_digest;
    std::uint64_t bytes_hashed = 0;
    std::uint64_t files_hashed = 0;
    std::uint64_t directories_hashed = 0;
};

// Purpose: Optionally compute a file integrity hash.
// Inputs: `path` is the existing file to hash and `mode` selects disabled or SHA-256 hashing. The optional
// synchronous checkpoint runs before each bounded file read and can throw to cancel.
// Outputs: Returns attempted/algorithm/digest data; throws `ArchiveError` when hashing is enabled and the file/provider
// cannot be opened.
IntegrityResult hash_file(const std::filesystem::path& path, IntegrityMode mode,
                          const ProgressCheckpoint& checkpoint = {});

// Validate the CLI's expected SHA-256 option and return the lowercase provider representation.
std::string normalize_expected_sha256(std::string digest);

// Hash a caller-pinned archive and return the verified digest. The expected digest is normalized ASCII hex.
// A mismatch or cancelled read throws before the caller can use the archive.
IntegrityResult require_matching_sha256(const std::filesystem::path& path, std::string_view expected,
                                        const ProgressCheckpoint& checkpoint = {});

// Purpose: Optionally compute a file or deterministic directory-tree integrity hash.
// Inputs: `path` is an existing regular file or directory and `mode` selects disabled or SHA-256 hashing.
// Outputs: Returns attempted/algorithm/target/digest/count data; throws `ArchiveError` for missing or unsupported
// targets.
IntegrityResult hash_path(const std::filesystem::path& path, IntegrityMode mode);

}  // namespace flitzzip
