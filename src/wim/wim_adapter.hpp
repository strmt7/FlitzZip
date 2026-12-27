#pragma once

#include "core/archive.hpp"

#include <cstdint>
#include <filesystem>

namespace flitzzip {

struct ArchiveInventory;
struct ExtractionDestination;

// Internal explicit engineering selection. Existing normal builds retain
// the legacy wimlib route. Only the deliberately non-installed original-only
// engineering build routes ordinary entry points to the bounded streamed
// Unicode candidate. Neither route is an automatic fallback for unsupported
// or corrupt input; the candidate is not a retail backend.
enum class WimReadBackend : std::uint8_t {
    LegacyEngineeringWimlib,
    OriginalClassicCandidate,
    OriginalClassicUnicodeCandidate,
    OriginalClassicStreamedCandidate,
    OriginalClassicStreamedExtractionCandidate,
    OriginalClassicStreamedUnicodeCandidate,
    OriginalClassicStreamedUnicodeExtractionCandidate,
    // Aggregate verification only; private lookup ordinals are not XML image identities.
    OriginalClassicStreamedMultiImageVerificationCandidate,
    // Aggregate verification only; ordinary attributes remain archive metadata, not restore instructions.
    OriginalClassicStreamedOrdinaryAttributesVerificationCandidate,
    // Explicit payload-only inspection, verification and restore; no attribute or ACL application.
    OriginalClassicStreamedOrdinaryAttributesPayloadCandidate,
    // Aggregate verification only; security references remain metadata, never a restore or access decision.
    OriginalClassicStreamedSecurityReferencesVerificationCandidate,
    // Aggregate verification only; per-image security references never create a global ACL namespace.
    OriginalClassicStreamedMultiImageSecurityReferencesVerificationCandidate,
};

// Purpose: List the members of a standalone WIM at their eventual restore paths.
// Inputs: `archive_path` names the source to pin. Optional `checkpoint` may cancel synchronously.
// Outputs: Returns declared sizes and normalized paths, including image prefixes for multi-image WIMs.
// Legacy inspection leaves member payloads unchecked; the separate original-only engineering profile verifies them.
// Source, runtime, metadata and cancellation failures propagate.
ArchiveInventory inspect_wim(const std::filesystem::path& archive_path, const ProgressCheckpoint& checkpoint = {});

// Purpose: Read back every resource in a supported standalone WIM without extracting files.
// Inputs: `archive_path` names the source to pin. Optional `progress_callback` may cancel synchronously.
// Outputs: Returns logical member counts and bytes after metadata, optional integrity table, and resource checks.
OperationStats verify_wim(const std::filesystem::path& archive_path, const ProgressCallback& progress_callback = {});

// Purpose: Restore a standalone WIM through the selected Windows x64 engineering backend.
// Normal builds retain the legacy runtime; the non-installed original-only build selects the bounded candidate.
// Inputs: `archive_path` names a standalone `.wim` file. `destination` is the restore root and `overwrite` controls
// regular-file replacement. Optional `progress_callback` may cancel during metadata admission, staging, or publication.
// Outputs: Returns statistics after restoring the admitted images. Every image is staged privately before files are
// published. Runtime, archive, I/O, and callback failures throw and the private staging reservation is cleaned up.
OperationStats extract_wim(const std::filesystem::path& archive_path, const std::filesystem::path& destination,
                           bool overwrite, const ProgressCallback& progress_callback = {});

// Purpose: Restore WIM payloads and modification times through direct or staged publication.
// Inputs: `archive_path` and `progress_callback` follow `extract_wim`.
// `output` specifies the destination, overwrite policy and optional active publication transaction.
// Outputs: Returns completed archive statistics. Applies explicit directory times after direct restore or
// transfers them to the transaction. An image root uses the destination's filesystem metadata.
OperationStats extract_wim_in_context(const std::filesystem::path& archive_path, const ExtractionDestination& output,
                                      const ProgressCallback& progress_callback);

// Explicit development-only read profile (separate names preserve the ordinary function pointers); the classic
// candidate verifies the complete admitted resource slate before inspect, verify or restore. It is deliberately
// narrower than the established WIM/ESD engineering backend. The separately explicit Unicode candidate also admits
// strict UTF16 names and absent unnamed streams, but no new integrity, image or compression mode. A separately explicit
// ASCII streamed candidate admits inspect/verify only, with bounded held-source reads and no retained payload or
// restore fallback. A separate explicit ASCII streamed extraction candidate verifies, stages and checks a complete
// private roster before per-file checked publication. A separately explicit held-streamed Unicode candidate admits
// inspection and verification of strict UTF16 names and absent empty unnamed streams. It never enters an extraction
// route. The separate explicit Unicode streamed extraction candidate admits only checked per-file restore of the same
// profile, including exact absent-empty publication; it is not an automatic route or a general WIM/ESD backend.
// The separate ordinary-attribute payload candidate retains the full typed metadata through the checked data join,
// then projects paths, payloads and modification times only; archive attributes and security are never applied.
// The separate security-reference candidate verifies a bounded ASCII single-image reference relation and every
// distinct payload digest on one held source; it exposes no inventory, destination or security application.
// The separate multi-image security-reference verifier retains independent image namespaces and checks
// the complete shared data-resource relation; it likewise exposes only aggregate verification statistics.
ArchiveInventory inspect_wim_with_backend(const std::filesystem::path& archive_path,
                                          const ProgressCheckpoint& checkpoint, WimReadBackend backend);
OperationStats verify_wim_with_backend(const std::filesystem::path& archive_path,
                                       const ProgressCallback& progress_callback, WimReadBackend backend);
OperationStats extract_wim_with_backend(const std::filesystem::path& archive_path,
                                        const std::filesystem::path& destination, bool overwrite,
                                        const ProgressCallback& progress_callback, WimReadBackend backend);
OperationStats extract_wim_in_context_with_backend(const std::filesystem::path& archive_path,
                                                   const ExtractionDestination& output,
                                                   const ProgressCallback& progress_callback, WimReadBackend backend);

}  // namespace flitzzip
