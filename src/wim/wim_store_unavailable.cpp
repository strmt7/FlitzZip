// Original Store candidate: intentionally no WIM reader, loader or destination I/O.
// Restore/verification parity remains a separate engineering qualification.
#if !defined(_WIN32) || !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64EC)
#error Original Store candidate WIM boundary requires Windows x64
#endif
#if !defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) || FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE != 1
#error Original Store candidate WIM boundary requires explicit candidate selection
#endif
#if !defined(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING) || FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING != 0
#error Original Store candidate cannot include the historical WIM backend
#endif
#if !defined(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE) || FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE != 0
#error Original Store candidate cannot include the classic WIM engineering backend
#endif

#include "wim/wim_adapter.hpp"
#include "core/archive_inspection.hpp"
#include "core/file_publish.hpp"
#include "core/result.hpp"

namespace flitzzip {
namespace {

[[noreturn]] void reject_ordinary() {
    throw ArchiveError("WIM/ESD support is not available in this Store candidate");
}

[[noreturn]] void reject_explicit(WimReadBackend backend) {
    switch (backend) {
    case WimReadBackend::LegacyEngineeringWimlib:
        throw ArchiveError("legacy WIM engineering backend is not built");
    case WimReadBackend::OriginalClassicCandidate:
    case WimReadBackend::OriginalClassicUnicodeCandidate:
    case WimReadBackend::OriginalClassicStreamedCandidate:
    case WimReadBackend::OriginalClassicStreamedExtractionCandidate:
    case WimReadBackend::OriginalClassicStreamedUnicodeCandidate:
    case WimReadBackend::OriginalClassicStreamedUnicodeExtractionCandidate:
    case WimReadBackend::OriginalClassicStreamedMultiImageVerificationCandidate:
    case WimReadBackend::OriginalClassicStreamedOrdinaryAttributesVerificationCandidate:
    case WimReadBackend::OriginalClassicStreamedOrdinaryAttributesPayloadCandidate:
    case WimReadBackend::OriginalClassicStreamedSecurityReferencesVerificationCandidate:
    case WimReadBackend::OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate:
        throw ArchiveError("classic WIM candidate is not built");
    }
    throw ArchiveError("unknown WIM read backend");
}

}  // namespace

ArchiveInventory inspect_wim(const std::filesystem::path&, const ProgressCheckpoint&) {
    reject_ordinary();
}

OperationStats verify_wim(const std::filesystem::path&, const ProgressCallback&) {
    reject_ordinary();
}

OperationStats extract_wim(const std::filesystem::path&, const std::filesystem::path&, bool, const ProgressCallback&) {
    reject_ordinary();
}

OperationStats extract_wim_in_context(const std::filesystem::path&, const ExtractionDestination&,
                                      const ProgressCallback&) {
    reject_ordinary();
}

ArchiveInventory inspect_wim_with_backend(const std::filesystem::path&, const ProgressCheckpoint&,
                                          WimReadBackend backend) {
    reject_explicit(backend);
}

OperationStats verify_wim_with_backend(const std::filesystem::path&, const ProgressCallback&, WimReadBackend backend) {
    reject_explicit(backend);
}

OperationStats extract_wim_with_backend(const std::filesystem::path&, const std::filesystem::path&, bool,
                                        const ProgressCallback&, WimReadBackend backend) {
    reject_explicit(backend);
}

OperationStats extract_wim_in_context_with_backend(const std::filesystem::path&, const ExtractionDestination&,
                                                   const ProgressCallback&, WimReadBackend backend) {
    reject_explicit(backend);
}

}  // namespace flitzzip
