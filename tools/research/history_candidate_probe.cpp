#include "core/archive.hpp"
#include "core/archive_history_encode.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/file_size.hpp"
#include "core/result.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace flitzzip::research {
namespace {

struct ProbeOptions {
    HistoryCandidatePolicy policy;
    std::uint32_t block_size = kDefaultArchiveBlockBytes;
    std::filesystem::path output;
    std::vector<std::filesystem::path> roots;
};

// Purpose: Parse one strictly positive bounded research integer.
// Inputs: Complete wide argument and inclusive cap. Outputs: Exact integer or invalid_argument.
std::uint32_t positive(std::wstring_view text, std::uint32_t cap) {
    std::uint32_t result = 0U;
    for (const auto character : text) {
        if (character < L'0' || character > L'9') {
            throw std::invalid_argument("history probe integer differs");
        }
        const auto digit = static_cast<std::uint32_t>(character - L'0');
        if (digit > cap || result > (cap - digit) / 10U) {
            throw std::invalid_argument("history probe integer exceeds its bound");
        }
        result = result * 10U + digit;
    }
    if (result == 0U) {
        throw std::invalid_argument("history probe integer must be positive");
    }
    return result;
}

// Purpose: Resolve one supported existing CPU slab portfolio.
// Inputs: Explicit research mode name. Outputs: Corresponding native CPU policy.
NativeCompressionMode slab_mode(std::wstring_view mode) {
    if (mode == L"standard") {
        return NativeCompressionMode::Standard;
    }
    if (mode == L"structured") {
        return NativeCompressionMode::CpuStructured;
    }
    if (mode == L"portfolio") {
        return NativeCompressionMode::CpuPortfolio;
    }
    if (mode == L"density") {
        return NativeCompressionMode::CpuDensity;
    }
    throw std::invalid_argument("history probe slab mode differs");
}

// Purpose: Resolve an optional explicit existing PPMd trial policy.
// Inputs: Complete wide research argument. Outputs: Trial policy or invalid_argument.
HistoryPpmdTrials ppmd_trials(std::wstring_view value) {
    if (value == L"default") {
        return HistoryPpmdTrials::CodecDefault;
    }
    if (value == L"ascending") {
        return HistoryPpmdTrials::AllAscending;
    }
    if (value == L"descending") {
        return HistoryPpmdTrials::AllDescending;
    }
    if (value == L"12") {
        return HistoryPpmdTrials::Order12;
    }
    if (value == L"10-12") {
        return HistoryPpmdTrials::Orders10And12;
    }
    throw std::invalid_argument("history probe PPMd trial policy differs");
}

// Purpose: Parse explicit bounded history candidate settings and chronological snapshot roots.
// Inputs: Complete Windows UTF-16 command arguments. Outputs: Admitted probe request or invalid_argument.
ProbeOptions parse_options(int argc, wchar_t** argv) {
    ProbeOptions options;
    options.policy.prefix_effort = static_cast<int>(positive(argv[1], 22U));
    options.policy.slab_mode = slab_mode(argv[2]);
    options.policy.slab_effort = static_cast<int>(positive(argv[3], 9U));
    options.block_size = positive(argv[4], 8192U) * 1024U;
    if (options.block_size != 1024U * 1024U && options.block_size != 8192U * 1024U) {
        throw std::invalid_argument("history probe requires 1024 or 8192 KiB block target");
    }
    options.output = argv[5];
    int first_root = 6;
    if (std::wstring_view(argv[6]) == L"--ppmd-orders") {
        if (argc < 10) {
            throw std::invalid_argument("history probe PPMd orders require a value and two roots");
        }
        options.policy.ppmd_trials = ppmd_trials(argv[7]);
        first_root = 8;
    }
    if (argc - first_root < 2 || argc - first_root > 256) {
        throw std::invalid_argument("history probe requires 2-256 ordered roots");
    }
    for (int i = first_root; i < argc; ++i) {
        options.roots.emplace_back(argv[i]);
    }
    return options;
}

// Purpose: Materialize and verify one complete native history candidate without ordinary incumbent comparison.
// Inputs: Explicit candidate policy, ordered sources and output target. Outputs: Report of candidate or exact no-gain
// result.
void run(const ProbeOptions& request) {
    const auto started = std::chrono::steady_clock::now();
    const auto manifest = build_creation_manifest(request.roots, request.output);
    const auto roots = resolve_history_roots(request.roots, manifest);
    CompressOptions options;
    options.force_cpu = true;
    options.gpu_required = false;
    options.block_size = request.block_size;
    FilePublishTransaction publication(request.output);
    if (!try_write_history_candidate(manifest, roots, options, publication.staging_path(), {}, request.policy)) {
        std::cout << "candidate=false original_bytes=" << manifest.total_file_bytes << '\n';
        return;
    }
    const auto candidate_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    ExtractOptions decode;
    decode.force_cpu = true;
    decode.gpu_required = false;
    decode.worker_count = 1U;
    const auto checked = verify_flzip(publication.staging_path(), decode);
    if (checked.output_bytes != manifest.total_file_bytes || checked.entries != manifest.entries.size()) {
        throw ArchiveError("history candidate readback accounting differs");
    }
    const auto bytes = regular_file_size(publication.staging_path());
    publication.commit(false);
    const auto total_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    std::cout << "candidate=true original_bytes=" << checked.output_bytes << " archive_bytes=" << bytes
              << " candidate_seconds=" << candidate_seconds << " seconds=" << total_seconds << '\n';
}

}  // namespace
}  // namespace flitzzip::research

// Purpose: Run the explicit non-installed native history candidate comparison.
// Inputs: Prefix effort, slab mode/effort, block KiB, output and ordered directories.
// Outputs: Verified complete candidate or no-reference receipt; nonzero exit on failure.
int wmain(int argc, wchar_t** argv) {
    using namespace flitzzip::research;
    try {
        if (argc < 8 || argc > 264) {
            std::cerr << "Usage: flitzzip_history_candidate_research PREFIX_EFFORT "
                         "standard|structured|portfolio|density SLAB_EFFORT BLOCK_KIB OUTPUT "
                         "[--ppmd-orders default|ascending|descending|12|10-12] ROOT ROOT...\n";
            return 2;
        }
        run(parse_options(argc, argv));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
