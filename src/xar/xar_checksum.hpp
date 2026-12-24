#pragma once

#include "core/result.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#include <limits>
#include <memory>
#endif

namespace flitzzip::xar_detail {

// The numeric values are the standard XAR v1 TOC checksum field.
enum class ChecksumAlgorithm : std::uint32_t { None = 0, Sha1 = 1, Md5 = 2, Sha256 = 3, Sha512 = 4 };

using ChecksumDigest = std::array<unsigned char, 64>;

struct ChecksumInfo {
    std::size_t size;
    std::string_view name;
};

inline constexpr std::array<ChecksumInfo, 5> kChecksumInfo{{
    {0U, "none"},
    {20U, "SHA-1"},
    {16U, "MD5"},
    {32U, "SHA-256"},
    {64U, "SHA-512"},
}};

constexpr const ChecksumInfo& checksum_info(ChecksumAlgorithm algorithm) {
    const auto index = static_cast<std::uint32_t>(algorithm);
    if (index >= kChecksumInfo.size()) {
        throw ArchiveError("unsupported XAR checksum algorithm identifier");
    }
    return kChecksumInfo[index];
}

// Hash one XAR byte extent through Windows CNG. The caller chooses the
// format-defined algorithm and provides borrowed input spans.
class ChecksumHasher {
  public:
#ifdef _WIN32
    explicit ChecksumHasher(ChecksumAlgorithm algorithm) : size_(checksum_info(algorithm).size) {
        BCRYPT_HASH_HANDLE hash = nullptr;
        // Windows allocates and frees the hash object when the buffer is null.
        const auto created = BCryptCreateHash(algorithm_handle(algorithm), &hash, nullptr, 0, nullptr, 0, 0);
        hash_.reset(hash);
        if (created != 0) {
            throw ArchiveError("cannot create Windows XAR checksum");
        }
    }

    void update(std::span<const unsigned char> bytes) {
        if (bytes.size() > std::numeric_limits<ULONG>::max() ||
            BCryptHashData(hash_.get(), const_cast<PUCHAR>(bytes.data()), static_cast<ULONG>(bytes.size()), 0) != 0) {
            throw ArchiveError("Windows XAR checksum update failed");
        }
    }

    // Finalize once. The bytes after the selected digest are zero.
    ChecksumDigest finish() {
        ChecksumDigest bytes{};
        if (BCryptFinishHash(hash_.get(), bytes.data(), static_cast<ULONG>(size_), 0) != 0) {
            throw ArchiveError("Windows XAR checksum finalize failed");
        }
        return bytes;
    }

  private:
    struct CloseAlgorithm {
        void operator()(BCRYPT_ALG_HANDLE handle) const noexcept {
            BCryptCloseAlgorithmProvider(handle, 0);
        }
    };
    struct CloseHash {
        void operator()(BCRYPT_HASH_HANDLE handle) const noexcept {
            BCryptDestroyHash(handle);
        }
    };
    using AlgorithmHandle = std::unique_ptr<void, CloseAlgorithm>;

    static AlgorithmHandle open_algorithm(const wchar_t* name) {
        BCRYPT_ALG_HANDLE raw = nullptr;
        const auto status = BCryptOpenAlgorithmProvider(&raw, name, nullptr, 0);
        AlgorithmHandle handle(raw);
        if (status != 0) {
            throw ArchiveError("cannot open Windows XAR checksum provider");
        }
        return handle;
    }

    // Provider lookup is expensive. Each immutable provider is opened on
    // first use and shared by independent member hash objects.
    static BCRYPT_ALG_HANDLE algorithm_handle(ChecksumAlgorithm algorithm) {
        switch (algorithm) {
        case ChecksumAlgorithm::Sha1: {
            static const auto provider = open_algorithm(BCRYPT_SHA1_ALGORITHM);
            return provider.get();
        }
        case ChecksumAlgorithm::Md5: {
            static const auto provider = open_algorithm(BCRYPT_MD5_ALGORITHM);
            return provider.get();
        }
        case ChecksumAlgorithm::Sha256: {
            static const auto provider = open_algorithm(BCRYPT_SHA256_ALGORITHM);
            return provider.get();
        }
        case ChecksumAlgorithm::Sha512: {
            static const auto provider = open_algorithm(BCRYPT_SHA512_ALGORITHM);
            return provider.get();
        }
        case ChecksumAlgorithm::None:
            break;
        }
        throw ArchiveError("cannot hash XAR content without a checksum algorithm");
    }

    std::size_t size_;
    std::unique_ptr<void, CloseHash> hash_;
#else
    explicit ChecksumHasher(ChecksumAlgorithm) {
        throw ArchiveError("XAR checksum verification requires Windows CNG");
    }
    void update(std::span<const unsigned char>) {
        throw ArchiveError("XAR checksum verification requires Windows CNG");
    }
    ChecksumDigest finish() {
        throw ArchiveError("XAR checksum verification requires Windows CNG");
    }
#endif
};

}  // namespace flitzzip::xar_detail
