#pragma once

#include "core/progress.hpp"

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
