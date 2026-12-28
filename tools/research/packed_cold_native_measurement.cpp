// Original standalone development measurement of the existing native packed-cold V1
// programmatic profiles. No CLI/default, format, Store or product graph change.
// Invoke only under the separately admitted hosted private synthetic actor.
#ifndef _WIN32
#error "The native measurement owner requires Windows"
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "core/archive.hpp"
#include "packed_cold_measurement_model.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace model = flitzzip::research::packed_cold_measure;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using flitzzip::CompressOptions;
using flitzzip::ExtractOptions;
using flitzzip::NativeCompressionMode;
using flitzzip::NativePackedColdCost;
using flitzzip::NativePackedColdProfile;
using flitzzip::OperationStats;
using flitzzip::ProgressCallback;
using flitzzip::ProgressSnapshot;
using model::Byte;
using model::Bytes;
using model::Fault;
using model::Hold;
using model::Price;
using model::require;
using model::Spec;

constexpr std::uint32_t block = 1048576U;
constexpr int level = 9;
constexpr std::uint64_t time_bound_ns = 2700000000000U;
constexpr std::uint64_t required_available = 256U * 1024U * 1024U;
constexpr std::wstring_view root_prefix = L"flitz-packed-cold-v1-measurement-";
constexpr std::array<NativePackedColdProfile, model::arm_count> profiles{
    NativePackedColdProfile::Legacy, NativePackedColdProfile::Legacy, NativePackedColdProfile::P0V1,
    NativePackedColdProfile::P1V1, NativePackedColdProfile::P2V1};

class Handle {
  public:
    explicit Handle(HANDLE value) : value_(value) {
        require(value_ != INVALID_HANDLE_VALUE && value_ != nullptr, Fault::file);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() {
        if (value_ != INVALID_HANDLE_VALUE && value_ != nullptr) {
            (void)CloseHandle(value_);
        }
    }
    [[nodiscard]] HANDLE get() const noexcept {
        return value_;
    }
    void close_known() {
        const auto once = std::exchange(value_, INVALID_HANDLE_VALUE);
        require(once != INVALID_HANDLE_VALUE && once != nullptr, Fault::close);
        // Never repeat a failed close; the whole isolated measurement holds.
        require(CloseHandle(once) != FALSE, Fault::close);
    }

  private:
    HANDLE value_;
};

struct Mark {
    DWORD attributes;
    DWORD volume;
    DWORD file_hi;
    DWORD file_lo;
    DWORD links;
    DWORD write_hi;
    DWORD write_lo;
    std::uint64_t size;
    bool operator==(const Mark&) const = default;
};
Mark mark(const Handle& handle) {
    BY_HANDLE_FILE_INFORMATION value{};
    require(GetFileInformationByHandle(handle.get(), &value) != FALSE &&
                (value.nFileIndexHigh != 0U || value.nFileIndexLow != 0U),
            Fault::identity);
    return {value.dwFileAttributes,
            value.dwVolumeSerialNumber,
            value.nFileIndexHigh,
            value.nFileIndexLow,
            value.nNumberOfLinks,
            value.ftLastWriteTime.dwHighDateTime,
            value.ftLastWriteTime.dwLowDateTime,
            (static_cast<std::uint64_t>(value.nFileSizeHigh) << 32U) | value.nFileSizeLow};
}
bool directory_identity(const Mark& a, const Mark& b) noexcept {
    return a.volume == b.volume && a.file_hi == b.file_hi && a.file_lo == b.file_lo && a.attributes == b.attributes;
}
void require_directory(const Mark& value) {
    require((value.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U &&
                (value.attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0U,
            Fault::directory);
}
void require_regular(const Mark& value) {
    require((value.attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0U && value.links == 1U,
            Fault::file);
}
Handle open_directory(const fs::path& path) {
    return Handle(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
}
Handle open_regular(const fs::path& path) {
    return Handle(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
}
void root_lexical(const fs::path& root) {
    require(root.is_absolute() && root.lexically_normal() == root && root.native().size() <= 160U, Fault::directory);
    const auto drive = root.root_name().native();
    require(drive.size() == 2U && drive[1] == L':' &&
                ((drive[0] >= L'A' && drive[0] <= L'Z') || (drive[0] >= L'a' && drive[0] <= L'z')),
            Fault::directory);
    const auto leaf = root.filename().native();
    require(leaf.starts_with(root_prefix) && leaf.size() == root_prefix.size() + 16U, Fault::directory);
    for (const wchar_t ch : std::wstring_view(leaf).substr(root_prefix.size())) {
        require((ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'f'), Fault::directory);
    }
    require(GetDriveTypeW(root.root_path().c_str()) == DRIVE_FIXED, Fault::directory);
    std::array<wchar_t, 16U> filesystem{};
    require(GetVolumeInformationW(root.root_path().c_str(), nullptr, 0U, nullptr, nullptr, nullptr, filesystem.data(),
                                  static_cast<DWORD>(filesystem.size())) != FALSE &&
                filesystem[0] == L'N' && filesystem[1] == L'T' && filesystem[2] == L'F' && filesystem[3] == L'S' &&
                filesystem[4] == L'\0',
            Fault::directory);
    // Inspect the exact admitted ancestors root-first, never query a
    // descendant after observing a reparse ancestor. It is not atomic.
    std::vector<fs::path> ancestors;
    ancestors.reserve(32U);
    for (auto current = root; !current.empty();) {
        require(ancestors.size() < 32U, Fault::directory);
        ancestors.push_back(current);
        const auto parent = current.parent_path();
        if (parent == current) {
            break;
        }
        current = parent;
    }
    require(!ancestors.empty() && ancestors.back() == root.root_path(), Fault::directory);
    for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
        const auto attr = GetFileAttributesW(it->c_str());
        require(attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0U &&
                    (attr & FILE_ATTRIBUTE_REPARSE_POINT) == 0U,
                Fault::directory);
    }
}
void require_available(const fs::path& root) {
    ULARGE_INTEGER available{};
    require(GetDiskFreeSpaceExW(root.c_str(), &available, nullptr, nullptr) != FALSE &&
                available.QuadPart >= required_available,
            Fault::budget);
}
void create_dir(const fs::path& path) {
    require(CreateDirectoryW(path.c_str(), nullptr) != FALSE, Fault::directory);
    auto owner = open_directory(path);
    require_directory(mark(owner));
    owner.close_known();
}
void expect_absent(const fs::path& path) {
    const auto attrs = GetFileAttributesW(path.c_str());
    require(attrs == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND, Fault::file);
}
Mark write_source(const fs::path& path, model::View body) {
    require(!body.empty() && body.size() <= model::max_role, Fault::fixture);
    Handle owner(CreateFileW(path.c_str(), GENERIC_WRITE | FILE_READ_ATTRIBUTES, 0U, nullptr, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    std::size_t done = 0U;
    while (done < body.size()) {
        const auto request = static_cast<DWORD>(std::min<std::size_t>(body.size() - done, 65536U));
        DWORD amount = 0U;
        require(WriteFile(owner.get(), body.data() + done, request, &amount, nullptr) != FALSE && amount > 0U &&
                    amount <= request,
                Fault::file);
        done += amount;
    }
    require(FlushFileBuffers(owner.get()) != FALSE, Fault::file);
    const auto final_mark = mark(owner);
    require_regular(final_mark);
    require(final_mark.size == body.size(), Fault::identity);
    owner.close_known();
    auto named = open_regular(path);
    const auto retired = mark(named);
    require_regular(retired);
    require(final_mark.volume == retired.volume && final_mark.file_hi == retired.file_hi &&
                final_mark.file_lo == retired.file_lo && retired.size == body.size(),
            Fault::identity);
    named.close_known();
    return retired;
}
Bytes read_held(const Handle& owner, std::size_t size) {
    const LARGE_INTEGER zero{};
    require(SetFilePointerEx(owner.get(), zero, nullptr, FILE_BEGIN) != FALSE, Fault::file);
    Bytes bytes(size);
    std::size_t done = 0U;
    while (done < size) {
        const auto request = static_cast<DWORD>(std::min<std::size_t>(size - done, 65536U));
        DWORD amount = 0U;
        require(ReadFile(owner.get(), bytes.data() + done, request, &amount, nullptr) != FALSE && amount > 0U &&
                    amount <= request,
                Fault::file);
        done += amount;
    }
    Byte extra{};
    DWORD amount = 0U;
    require(ReadFile(owner.get(), &extra, 1U, &amount, nullptr) != FALSE && amount == 0U, Fault::file);
    return bytes;
}
struct ReadBody {
    Bytes bytes;
    Mark identity;
};
ReadBody read_regular(const fs::path& path, std::uint64_t cap) {
    require(cap > 0U && cap <= model::max_logical + model::archive_overhead, Fault::extent);
    auto owner = open_regular(path);
    const auto before = mark(owner);
    require_regular(before);
    require(before.size > 0U && before.size <= cap, Fault::extent);
    const auto size = static_cast<std::size_t>(before.size);
    auto body = read_held(owner, size);
    require(read_held(owner, size) == body && mark(owner) == before, Fault::identity);
    owner.close_known();
    auto named = open_regular(path);
    require(mark(named) == before, Fault::identity);
    named.close_known();
    // Named repeat is not an atomic namespace identity guarantee.
    return {std::move(body), before};
}
std::wstring member_leaf(std::string_view ascii) {
    std::wstring out;
    out.reserve(ascii.size());
    for (const char ch : ascii) {
        out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(ch)));
    }
    return out;
}
Mark directory_names_exact(const fs::path& path, std::vector<std::wstring> expected) {
    require(expected.size() <= 31U, Fault::directory);
    auto owner = open_directory(path);
    const auto first = mark(owner);
    require_directory(first);
    std::vector<std::wstring> found;
    found.reserve(expected.size());
    for (const auto& entry : fs::directory_iterator(path)) {
        require(found.size() < expected.size(), Fault::directory);
        const auto name = entry.path().filename().native();
        require(std::find(expected.begin(), expected.end(), name) != expected.end(), Fault::directory);
        const auto attributes = GetFileAttributesW(entry.path().c_str());
        require(attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0U,
                Fault::directory);
        found.push_back(name);
    }
    std::ranges::sort(found);
    std::ranges::sort(expected);
    require(found == expected, Fault::directory);
    require(directory_identity(first, mark(owner)), Fault::identity);
    owner.close_known();
    return first;
}
Mark directory_exact(const fs::path& path, std::span<const Spec> expected) {
    std::vector<std::wstring> names;
    names.reserve(expected.size());
    for (const auto& row : expected) {
        names.push_back(member_leaf(row.name));
    }
    return directory_names_exact(path, std::move(names));
}
struct Inputs {
    fs::path root;
    Mark root_mark{};
    std::vector<fs::path> paths;
    std::vector<Bytes> bodies;
    std::vector<Mark> identities;
};
Inputs make_inputs(const fs::path& root, std::span<const Spec> rows) {
    create_dir(root);
    Inputs inputs{root, {}, {}, {}, {}};
    inputs.paths.reserve(rows.size());
    inputs.bodies.reserve(rows.size());
    inputs.identities.reserve(rows.size());
    for (const auto& row : rows) {
        auto body = model::generate(row);
        const auto path = root / member_leaf(row.name);
        inputs.identities.push_back(write_source(path, body));
        inputs.paths.push_back(path);
        inputs.bodies.push_back(std::move(body));
    }
    inputs.root_mark = directory_exact(root, rows);
    return inputs;
}
Mark verify_files(const fs::path& root, std::span<const Spec> rows, std::span<const Bytes> bodies,
                  std::span<const Mark> expected_identities = {}) {
    require(rows.size() == bodies.size() && (expected_identities.empty() || expected_identities.size() == rows.size()),
            Fault::identity);
    const auto root_mark = directory_exact(root, rows);
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto observed = read_regular(root / member_leaf(rows[i].name), rows[i].extent);
        require(observed.bytes == bodies[i] &&
                    (expected_identities.empty() || observed.identity == expected_identities[i]),
                Fault::identity);
    }
    return root_mark;
}
void verify_inputs(const Inputs& inputs, std::span<const Spec> rows) {
    const auto root_mark = verify_files(inputs.root, rows, inputs.bodies, inputs.identities);
    require(directory_identity(inputs.root_mark, root_mark), Fault::identity);
}

struct Deadline {
    Clock::time_point end = Clock::now() + std::chrono::minutes(45);
    void check() const {
        require(Clock::now() < end, Fault::deadline);
    }
    ProgressCallback observer() const {
        return [this](const ProgressSnapshot&) { check(); };
    }
};
struct Timed {
    OperationStats stats;
    std::uint64_t ns;
};
template <class F> Timed measured(const Deadline& deadline, F&& call) {
    deadline.check();
    const auto start = Clock::now();
    auto result = call();
    const auto stop = Clock::now();
    deadline.check();
    const auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
    require(duration > 0 && static_cast<std::uint64_t>(duration) <= time_bound_ns, Fault::deadline);
    return {std::move(result), static_cast<std::uint64_t>(duration)};
}
struct Charge {
    std::uint64_t total = 0U;
    void add(std::uint64_t value) {
        require(total <= model::named_output_bound && value <= model::named_output_bound - total, Fault::budget);
        total += value;
    }
};
CompressOptions compress_options(std::size_t arm) {
    require(arm < model::arm_count, Fault::fixture);
    CompressOptions options;
    options.gpu_required = false;
    options.force_cpu = true;
    options.chunk_size = block;
    options.block_size = block;
    options.worker_count = 1U;
    options.max_inflight_chunks = 1U;
    options.compression_level = level;
    options.compression_mode = NativeCompressionMode::CpuDensity;
    options.verify_after_write = true;
    options.pack_small_files = arm != 0U;
    options.packed_cold_profile = profiles[arm];
    // Other existing expensive/format-changing policies remain explicitly off.
    require(!options.deduplicate && !options.deduplicate_streaming && !options.history && !options.compact_index,
            Fault::product);
    return options;
}
ExtractOptions extract_options() {
    ExtractOptions options;
    options.gpu_required = false;
    options.force_cpu = true;
    options.overwrite = false;
    options.chunk_size = block;
    options.block_size = block;
    options.worker_count = 1U;
    options.max_inflight_chunks = 1U;
    return options;
}
NativePackedColdCost product_price(const Price& p) {
    return {p.payload, p.index, p.prefixes, p.complete, p.cold, p.cold_max, p.decoded, p.groups, p.version};
}
enum class Phase : std::uint8_t {
    root = 0U,
    fixture,
    source_before,
    compress,
    price,
    full,
    cold,
    source_after,
    repeat,
    result
};
struct Diagnostic {
    std::size_t cohort = 0U;
    std::size_t arm = 0U;
    std::size_t sample = 0U;
    std::size_t member = 0U;
    Phase phase = Phase::root;
};
struct Sample {
    std::uint64_t encode;
    std::uint64_t full;
    std::uint64_t cold;
};
struct Run {
    Price price;
    bool assessed;
    Bytes archive;
    Sample sample;
};
struct Arm {
    bool initialized = false;
    Price price{};
    bool assessed = false;
    Bytes archive{};
    std::array<Sample, model::repeats> samples{};
    std::size_t observed = 0U;
};
std::wstring decimal(std::size_t value) {
    return std::to_wstring(value);
}
bool check_product_receipt(const OperationStats& stats, const Price& price, const Bytes& archive, const Arm& u,
                           std::size_t arm, std::uint64_t logical, std::size_t members) {
    require(!stats.gpu_used && stats.entries == members && stats.input_bytes == logical &&
                stats.output_bytes == price.complete,
            Fault::product);
    if (arm < 2U) {
        require(!stats.packed_cold && (arm != 0U || price.groups == 0U), Fault::product);
        return true;
    }
    require(u.initialized && stats.packed_cold.has_value() && stats.packed_cold->profile == profiles[arm] &&
                stats.packed_cold->independent == product_price(u.price) &&
                stats.packed_cold->selected == product_price(price),
            Fault::product);
    const auto assessed = stats.packed_cold->assessed;
    model::require_profile_price(u.price, price, arm, assessed, archive == u.archive);
    return assessed;
}
std::uint64_t restore_members(const fs::path& archive, const fs::path& run, std::span<const Spec> rows,
                              const Inputs& inputs, const ExtractOptions& options, const Deadline& deadline,
                              const ProgressCallback& observer, std::size_t rotation, Diagnostic& diagnostic) {
    std::uint64_t total = 0U;
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto member = (rotation + i) % rows.size();
        diagnostic.member = member + 1U;
        const auto root = run / (L"cold-" + decimal(member));
        expect_absent(root);
        const auto sample = measured(deadline, [&] {
            return flitzzip::extract_flzip_member(archive, root, rows[member].name, options, observer);
        });
        require(!sample.stats.gpu_used && sample.stats.entries == 1U && total <= time_bound_ns &&
                    sample.ns <= time_bound_ns - total,
                Fault::product);
        total += sample.ns;
        (void)verify_files(root, rows.subspan(member, 1U), std::span<const Bytes>(inputs.bodies).subspan(member, 1U));
    }
    return total;
}
Run run_one(const fs::path& run, const Inputs& inputs, std::span<const Spec> rows, const Arm& u, std::size_t arm,
            std::size_t rotation, const Deadline& deadline, Charge& charge, Diagnostic& diagnostic) {
    deadline.check();
    diagnostic.phase = Phase::source_before;
    diagnostic.member = 0U;
    create_dir(run);
    verify_inputs(inputs, rows);
    const auto logical = model::fixture_geometry(rows);
    const auto archive_path = run / L"archive.flzip";
    expect_absent(archive_path);
    const auto observer = deadline.observer();
    const auto encoder = compress_options(arm);
    diagnostic.phase = Phase::compress;
    const auto compressed =
        measured(deadline, [&] { return flitzzip::compress_flzip(inputs.paths, archive_path, encoder, observer); });
    diagnostic.phase = Phase::price;
    auto archive = read_regular(archive_path, logical + model::archive_overhead);
    const auto price = model::price_archive(archive.bytes, rows);
    const auto assessed = check_product_receipt(compressed.stats, price, archive.bytes, u, arm, logical, rows.size());
    charge.add(price.complete);
    const auto decoder = extract_options();
    const auto full_root = run / L"full";
    expect_absent(full_root);
    diagnostic.phase = Phase::full;
    const auto full =
        measured(deadline, [&] { return flitzzip::extract_flzip(archive_path, full_root, decoder, observer); });
    require(!full.stats.gpu_used && full.stats.entries == rows.size(), Fault::product);
    (void)verify_files(full_root, rows, inputs.bodies);
    charge.add(logical);
    diagnostic.phase = Phase::cold;
    const auto cold =
        restore_members(archive_path, run, rows, inputs, decoder, deadline, observer, rotation, diagnostic);
    charge.add(logical);
    diagnostic.phase = Phase::source_after;
    diagnostic.member = 0U;
    const auto repeated = read_regular(archive_path, logical + model::archive_overhead);
    require(repeated.bytes == archive.bytes && repeated.identity == archive.identity, Fault::identity);
    std::vector<std::wstring> run_names{L"archive.flzip", L"full"};
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        run_names.push_back(L"cold-" + decimal(i));
    }
    (void)directory_names_exact(run, std::move(run_names));
    verify_inputs(inputs, rows);
    deadline.check();
    diagnostic.phase = Phase::repeat;
    return {price, assessed, std::move(archive.bytes), {compressed.ns, full.ns, cold}};
}
void record(Arm& arm, Run run, bool warm) {
    if (warm) {
        require(!arm.initialized, Fault::repeat);
        arm.initialized = true;
        arm.price = run.price;
        arm.assessed = run.assessed;
        arm.archive = std::move(run.archive);
    } else {
        require(arm.initialized && arm.observed < model::repeats && arm.price == run.price &&
                    arm.assessed == run.assessed && arm.archive == run.archive,
                Fault::repeat);
        arm.samples[arm.observed++] = run.sample;
    }
}
struct Range {
    std::uint64_t min;
    std::uint64_t median;
    std::uint64_t max;
};
Range summarize(const Arm& arm, std::uint64_t Sample::* member) {
    require(arm.initialized && arm.observed == model::repeats, Fault::result);
    std::array<std::uint64_t, model::repeats> sorted{};
    for (std::size_t i = 0U; i < sorted.size(); ++i) {
        sorted[i] = arm.samples[i].*member;
    }
    std::ranges::sort(sorted);
    return {sorted.front(), sorted[2], sorted.back()};
}
struct Row {
    std::size_t cohort;
    std::size_t arm;
    std::size_t members;
    std::uint64_t logical;
    Price price;
    bool assessed;
    Range encode;
    Range full;
    Range cold;
};
void cohort_run(const fs::path& root, std::size_t ordinal, const Deadline& deadline, Charge& charge,
                std::vector<Row>& output, Diagnostic& diagnostic) {
    diagnostic.phase = Phase::fixture;
    diagnostic.arm = 0U;
    diagnostic.sample = 0U;
    diagnostic.member = 0U;
    const auto rows = model::cohort(ordinal);
    const auto logical = model::fixture_geometry(rows);
    require(logical == model::cohort_logical[ordinal], Fault::fixture);
    const auto owned = root / (L"cohort-" + decimal(ordinal + 1U));
    create_dir(owned);
    const auto inputs = make_inputs(owned / L"source", rows);
    charge.add(logical);
    std::array<Arm, model::arm_count> arms{};
    std::vector<std::wstring> cohort_names{L"source"};
    cohort_names.reserve(31U);
    // Each policy has one full/cold verified warm-up, excluded from timing.
    // Warm-up U first establishes the independent receipt for every profile.
    for (std::size_t arm = 0U; arm < arms.size(); ++arm) {
        diagnostic.arm = arm;
        diagnostic.sample = 0U;
        const auto run_name = L"warm-arm-" + decimal(arm);
        cohort_names.push_back(run_name);
        const auto run = owned / run_name;
        record(arms[arm], run_one(run, inputs, rows, arms[0], arm, arm, deadline, charge, diagnostic), true);
    }
    // Five fixed cyclic orders balance each policy's position exactly once.
    for (std::size_t repeat = 0U; repeat < model::repeats; ++repeat) {
        for (std::size_t slot = 0U; slot < arms.size(); ++slot) {
            const auto arm = (repeat + slot) % arms.size();
            diagnostic.arm = arm;
            diagnostic.sample = repeat + 1U;
            const auto run_name = L"repeat-" + decimal(repeat) + L"-arm-" + decimal(arm);
            cohort_names.push_back(run_name);
            const auto run = owned / run_name;
            record(arms[arm], run_one(run, inputs, rows, arms[0], arm, repeat + slot, deadline, charge, diagnostic),
                   false);
        }
    }
    diagnostic.phase = Phase::source_after;
    verify_inputs(inputs, rows);
    (void)directory_names_exact(owned, std::move(cohort_names));
    diagnostic.phase = Phase::result;
    for (std::size_t arm = 0U; arm < arms.size(); ++arm) {
        const auto& state = arms[arm];
        output.push_back({ordinal + 1U, arm, rows.size(), logical, state.price, state.assessed,
                          summarize(state, &Sample::encode), summarize(state, &Sample::full),
                          summarize(state, &Sample::cold)});
    }
}
void print_range(const Range& range) {
    std::cout << range.min << '/' << range.median << '/' << range.max;
}
void print_row(const Row& row) {
    const auto& p = row.price;
    std::cout << "ZIP_PACKED_COLD_V1_MEASURE_ROW cohort=" << row.cohort << " arm=" << row.arm
              << " members=" << row.members << " logical=" << row.logical << " assessed=" << (row.assessed ? 1U : 0U)
              << " price=" << p.payload << '/' << p.index << '/' << p.prefixes << '/' << p.complete << '/' << p.cold
              << '/' << p.cold_max << '/' << p.decoded << '/' << p.groups << '/' << p.version << " encode_ns=";
    print_range(row.encode);
    std::cout << " full_ns=";
    print_range(row.full);
    std::cout << " cold_sum_ns=";
    print_range(row.cold);
    std::cout << '\n';
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    Diagnostic diagnostic;
    try {
        require(argc == 2 && argv != nullptr && argv[1] != nullptr, Fault::directory);
        const fs::path root(argv[1]);
        root_lexical(root);
        auto root_owner = open_directory(root);
        const auto root_mark = mark(root_owner);
        require_directory(root_mark);
        require(fs::is_empty(root), Fault::directory);
        require_available(root);
        const Deadline deadline;
        Charge charge;
        std::vector<Row> output;
        output.reserve(model::cohort_count * model::arm_count);
        std::vector<std::wstring> root_names;
        root_names.reserve(model::cohort_count);
        for (std::size_t i = 0U; i < model::cohort_count; ++i) {
            diagnostic.cohort = i + 1U;
            require(directory_identity(root_mark, mark(root_owner)), Fault::identity);
            require_available(root);
            root_names.push_back(L"cohort-" + decimal(i + 1U));
            cohort_run(root, i, deadline, charge, output, diagnostic);
        }
        diagnostic.phase = Phase::result;
        require(directory_identity(root_mark, directory_names_exact(root, std::move(root_names))), Fault::identity);
        require(output.size() == model::cohort_count * model::arm_count &&
                    directory_identity(root_mark, mark(root_owner)),
                Fault::result);
        root_owner.close_known();
        auto named_root = open_directory(root);
        require(directory_identity(root_mark, mark(named_root)), Fault::identity);
        named_root.close_known();
        deadline.check();
        // No partial result before every fixed row, byte restore and known
        // close. The outer actor must require the complete final marker too.
        for (const auto& row : output) {
            print_row(row);
        }
        std::cout << "ZIP_PACKED_COLD_V1_MEASURE state=PASS cohorts=8 arms=40 roles=86 logical=1167360 "
                     "level=9 chunk=1048576 block=1048576 workers=1 inflight=1 warmups=40 "
                     "observed=200 compress=240 full=240 cold=2580 observed_cold=2150 "
                     "basis=nonblind_synthetic physical_cold=0 gpu=0 store=0 named_bytes="
                  << charge.total << '\n';
        require(std::cout.good(), Fault::result);
        return 0;
    } catch (const Hold& e) {
        std::cout << "ZIP_PACKED_COLD_V1_MEASURE state=HOLD cohort=" << diagnostic.cohort << " arm=" << diagnostic.arm
                  << " sample=" << diagnostic.sample << " member=" << diagnostic.member
                  << " phase=" << static_cast<unsigned>(diagnostic.phase) << " reason=" << static_cast<unsigned>(e.why)
                  << '\n';
        return 78;
    } catch (...) {
        std::cout << "ZIP_PACKED_COLD_V1_MEASURE state=HOLD cohort=" << diagnostic.cohort << " arm=" << diagnostic.arm
                  << " sample=" << diagnostic.sample << " member=" << diagnostic.member
                  << " phase=" << static_cast<unsigned>(diagnostic.phase) << " reason=0\n";
        return 78;
    }
}
