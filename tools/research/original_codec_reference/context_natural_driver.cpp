// Private managed-Linux research driver for standalone independent context rows.
// Not a shipping codec, public archive CLI, timing test, or physical cold proof.
#include "direct_context_reference.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace {

namespace atom = flitzzip::research::direct_atom;
namespace context = flitzzip::research::direct_context;
namespace entropy = flitzzip::research::rans_reference;
using atom::Bytes;
using atom::Pair;

constexpr std::size_t kMemberLimit = 65536U;
constexpr std::size_t kFrameOverhead = 64U;
constexpr std::size_t kFrameLimit = kFrameOverhead + 2U * kMemberLimit;
static_assert(atom::kMax == kMemberLimit);
static_assert(atom::kFixed == kFrameOverhead);

[[noreturn]] void refuse(const char* reason) {
    throw std::runtime_error(reason);
}

class File {
  public:
    explicit File(int fd) : fd_(fd) {
        if (fd < 0) {
            refuse("open refused");
        }
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File(File&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    File& operator=(File&&) = delete;
    ~File() {
        if (fd_ >= 0) {
            (void)::close(fd_);
        }
    }
    [[nodiscard]] int get() const noexcept {
        return fd_;
    }
    void close_checked() {
        // Linux close is not retried: the descriptor may already be released.
        const auto fd = std::exchange(fd_, -1);
        if (fd < 0 || ::close(fd) != 0) {
            refuse("close refused");
        }
    }

  private:
    int fd_;
};

struct stat facts(int fd) {
    struct stat value{};
    if (::fstat(fd, &value) != 0) {
        refuse("fstat refused");
    }
    return value;
}

bool same_inode(const struct stat& a, const struct stat& b) noexcept {
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

bool same_time(const struct timespec& a, const struct timespec& b) noexcept {
    return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec;
}

bool unchanged(const struct stat& a, const struct stat& b) noexcept {
    // Atime is deliberately not a content or custody criterion.
    return same_inode(a, b) && a.st_mode == b.st_mode && a.st_uid == b.st_uid && a.st_gid == b.st_gid &&
           a.st_nlink == b.st_nlink && a.st_size == b.st_size && same_time(a.st_mtim, b.st_mtim) &&
           same_time(a.st_ctim, b.st_ctim);
}

void private_directory(const struct stat& value) {
    if (!S_ISDIR(value.st_mode) || value.st_uid != ::geteuid() || (value.st_mode & 07777U) != 0700U) {
        refuse("private directory required");
    }
}

std::size_t private_regular(const struct stat& value, std::size_t limit) {
    if (!S_ISREG(value.st_mode) || value.st_uid != ::geteuid() || value.st_nlink != 1U ||
        (value.st_mode & 07777U) != 0600U || value.st_size < 0 || static_cast<std::uintmax_t>(value.st_size) > limit) {
        refuse("private bounded regular file required");
    }
    return static_cast<std::size_t>(value.st_size);
}

File directory_at(int dir, const char* name) {
    File result(::openat(dir, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    private_directory(facts(result.get()));
    return result;
}

File file_at(int dir, const char* name) {
    // O_NONBLOCK prevents waiting on a hostile FIFO before fstat refuses it.
    return File(::openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
}

void exact_names(int directory, std::vector<std::string> expected) {
    // Independent open description; fdopendir on dup would share the cursor.
    const auto fd = ::openat(directory, ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        refuse("directory scan open refused");
    }
    auto* stream = ::fdopendir(fd);
    if (!stream) {
        (void)::close(fd);
        refuse("directory scan refused");
    }
    std::vector<std::string> names;
    bool valid = true;
    try {
        for (;;) {
            errno = 0;
            const auto* entry = ::readdir(stream);
            if (!entry) {
                if (errno != 0) {
                    valid = false;
                }
                break;
            }
            const std::string_view name(entry->d_name);
            if (name == "." || name == "..") {
                continue;
            }
            if (names.size() >= expected.size()) {
                valid = false;
                break;
            }
            names.emplace_back(name);
        }
    } catch (...) {
        (void)::closedir(stream);
        throw;
    }
    if (::closedir(stream) != 0) {
        valid = false;
    }
    std::sort(names.begin(), names.end());
    std::sort(expected.begin(), expected.end());
    if (!valid || names != expected) {
        refuse("private directory contents differ");
    }
}

Bytes read_exact_file(int fd, const struct stat& expected, std::size_t limit) {
    const auto size = private_regular(expected, limit);
    if (!unchanged(expected, facts(fd))) {
        refuse("file identity changed before read");
    }
    Bytes body(size);
    std::size_t done = 0U;
    while (done < body.size()) {
        const auto n = ::pread(fd, body.data() + done, body.size() - done, static_cast<off_t>(done));
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0 || static_cast<std::size_t>(n) > body.size() - done) {
            refuse("short or failed regular read");
        }
        done += static_cast<std::size_t>(n);
    }
    std::byte extra{};
    ssize_t tail = -1;
    do {
        tail = ::pread(fd, &extra, 1U, static_cast<off_t>(body.size()));
    } while (tail < 0 && errno == EINTR);
    if (tail != 0 || !unchanged(expected, facts(fd))) {
        refuse("regular EOF or custody differs");
    }
    return body;
}

struct Member {
    File file;
    struct stat physical;
    Bytes bytes;
};

Member input(int dir, const char* name) {
    auto file = file_at(dir, name);
    const auto physical = facts(file.get());
    auto bytes = read_exact_file(file.get(), physical, kMemberLimit);
    return Member{std::move(file), physical, std::move(bytes)};
}

std::string frame_name(unsigned level) {
    if (level > 9U)
        refuse("unexpected frame index");
    std::string name = "l0.bin";
    name[1U] = static_cast<char>('0' + level);
    return name;
}

Bytes produce(const Pair& originals, unsigned effort) {
    return context::encode(originals, effort);
}

Pair restore(const Bytes& wire) {
    // No original source, encoder state, or second file reaches the decoder.
    return context::decode(wire);
}

struct FrameReceipt {
    std::string name;
    struct stat physical;
    std::size_t bytes;
};

FrameReceipt save_frame(int dir, std::string name, const Bytes& frame, std::size_t bound) {
    if (frame.size() < kFrameOverhead || frame.size() > bound || bound > kFrameLimit) {
        refuse("whole frame bound differs");
    }
    File file(
        ::openat(dir, name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, static_cast<mode_t>(0600U)));
    const auto initial = facts(file.get());
    if (private_regular(initial, bound) != 0U) {
        refuse("new exclusive frame is not empty");
    }
    std::size_t done = 0U;
    while (done < frame.size()) {
        const auto n = ::write(file.get(), frame.data() + done, frame.size() - done);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0 || static_cast<std::size_t>(n) > frame.size() - done) {
            refuse("short or failed frame write");
        }
        done += static_cast<std::size_t>(n);
    }
    const auto final = facts(file.get());
    if (!same_inode(initial, final) || private_regular(final, bound) != frame.size()) {
        refuse("written frame identity or extent differs");
    }
    file.close_checked();
    return FrameReceipt{std::move(name), final, frame.size()};
}

void verify_input(int dir, const char* name, const Member& member) {
    // Reopen the current leaf, require original inode and every byte, and
    // retain the initial open file's identity until the final gate.
    auto fresh = file_at(dir, name);
    if (!unchanged(member.physical, facts(member.file.get())) || !unchanged(member.physical, facts(fresh.get())) ||
        read_exact_file(fresh.get(), member.physical, kMemberLimit) != member.bytes) {
        refuse("input changed during cohort");
    }
    fresh.close_checked();
}

void edit_word(Bytes& wire, std::size_t at, std::uint32_t x) {
    if (at > wire.size() || wire.size() - at < 4U)
        refuse("context selftest edit");
    for (unsigned i = 0U; i < 4U; ++i)
        wire[at + i] = static_cast<std::byte>((x >> (8U * i)) & 255U);
}
void self_seal(Bytes& wire) {
    edit_word(wire, 8U, static_cast<std::uint32_t>(wire.size()));
    edit_word(wire, 16U, atom::crc(std::span(wire).subspan(atom::kHeader)));
}
template <typename Action> void self_rejected(Action action, std::string_view expected, std::size_t& refusals) {
    try {
        action();
    } catch (const std::runtime_error& error) {
        if (std::string_view(error.what()) != expected)
            refuse("context selftest wrong refusal");
        ++refusals;
        return;
    }
    refuse("context selftest expected refusal");
}
int selftest() {
    Pair pair{Bytes(32768U), Bytes{std::byte{1}}};
    for (std::size_t i = 0U; i < pair[0].size(); ++i)
        pair[0][i] = static_cast<std::byte>(i % 64U);
    const auto low = context::encode(pair, 1U), high = context::encode(pair, 9U);
    if (low != context::retag_independent(atom::candidate(pair, {})) || low.size() != 24907U || high.size() != 334U ||
        context::profiles(high) != std::array<std::uint32_t, 2U>{8U, context::kRawProfile} ||
        context::decode(low) != pair || context::decode(high) != pair)
        refuse("context full synthetic frame");
    std::size_t refusals = 0U;
    const auto old = atom::candidate(pair, {});
    self_rejected([&] { (void)context::decode(old); }, "context frame", refusals);
    auto wrong = high;
    edit_word(wrong, 28U, 1U);
    self_seal(wrong);
    self_rejected([&] { (void)context::decode(wrong); }, "context row extent", refusals);
    wrong = high;
    edit_word(wrong, 12U, 1U);
    self_seal(wrong);
    self_rejected([&] { (void)context::decode(wrong); }, "context frame", refusals);
    wrong = high;
    edit_word(wrong, 36U, 2U);
    self_seal(wrong);
    self_rejected([&] { (void)context::decode(wrong); }, "context row extent", refusals);
    wrong = high;
    wrong.push_back(std::byte{0});
    self_seal(wrong);
    self_rejected([&] { (void)context::decode(wrong); }, "context row coverage", refusals);
    const Pair uniform{Bytes(512U, std::byte{0}), Bytes{}};
    wrong = context::encode(uniform, 1U);
    const auto alternate = entropy::encode(uniform[0], entropy::Options{9U, 0U, 12U}, uniform[0].size());
    if (!alternate || alternate->size() != atom::get(wrong, 32U, 4U))
        refuse("context alternate body extent");
    std::copy(alternate->begin(), alternate->end(), wrong.begin() + static_cast<std::ptrdiff_t>(atom::kFixed));
    self_seal(wrong);
    self_rejected([&] { (void)context::decode(wrong); }, "context profile held", refusals);
    if (refusals != 6U || std::printf("context natural selftest: full baseline/high decode, 6 refusals OK\n") < 0 ||
        std::fflush(stdout) != 0)
        refuse("context selftest marker");
    return 0;
}

int run() {
    auto top = directory_at(AT_FDCWD, ".");
    auto inputs = directory_at(top.get(), "inputs");
    auto output = directory_at(top.get(), "frames");
    const auto top_stat = facts(top.get());
    const auto inputs_stat = facts(inputs.get());
    const auto output_stat = facts(output.get());
    if (same_inode(top_stat, inputs_stat) || same_inode(top_stat, output_stat) ||
        same_inode(inputs_stat, output_stat) || top_stat.st_dev != inputs_stat.st_dev ||
        top_stat.st_dev != output_stat.st_dev) {
        refuse("private directory identities differ");
    }
    exact_names(inputs.get(), {"member0.bin", "member1.bin"});
    exact_names(output.get(), {});
    auto left = input(inputs.get(), "member0.bin");
    auto right = input(inputs.get(), "member1.bin");
    if (same_inode(left.physical, right.physical) || left.physical.st_dev != inputs_stat.st_dev ||
        right.physical.st_dev != inputs_stat.st_dev) {
        refuse("independent input files required");
    }
    const Pair originals{left.bytes, right.bytes};
    const auto bound = kFrameOverhead + left.bytes.size() + right.bytes.size();

    // All complete frames are independently produced. No selected subset,
    // implicit shared external dictionary, discarded header, or timing.
    std::array<std::size_t, 10U> sizes{};
    std::array<std::array<std::uint32_t, 2U>, 10U> profile_ids{};
    std::vector<FrameReceipt> receipts;
    receipts.reserve(10U);
    for (unsigned level = 0U; level <= 9U; ++level) {
        const auto frame = produce(originals, level);
        auto receipt = save_frame(output.get(), frame_name(level), frame, bound);
        auto reopened = file_at(output.get(), receipt.name.c_str());
        const auto cold = read_exact_file(reopened.get(), receipt.physical, bound);
        reopened.close_checked();
        if (cold != frame || restore(cold) != originals) {
            refuse("whole-frame reopened readback differs");
        }
        sizes[level] = cold.size();
        profile_ids[level] = context::profiles(cold);
        const auto cap = level == 0U ? 1U : context::kCutoffs[level - 1U];
        for (const auto id : profile_ids[level]) {
            if (id != context::kRawProfile && id >= cap)
                refuse("context selected outside effort");
        }
        if (level <= 1U && cold != context::retag_independent(atom::candidate(originals, {})))
            refuse("context prior independent complete baseline changed");
        if (level > 0U && sizes[level] > sizes[level - 1U])
            refuse("nested effort worsened complete frame size");
        receipts.push_back(std::move(receipt));
    }
    std::vector<std::string> expected;
    expected.reserve(receipts.size());
    for (const auto& receipt : receipts) {
        expected.push_back(receipt.name);
        auto fresh = file_at(output.get(), receipt.name.c_str());
        if (!unchanged(receipt.physical, facts(fresh.get())) ||
            private_regular(facts(fresh.get()), bound) != receipt.bytes) {
            refuse("output frame custody changed");
        }
        fresh.close_checked();
    }
    exact_names(output.get(), std::move(expected));
    exact_names(inputs.get(), {"member0.bin", "member1.bin"});
    verify_input(inputs.get(), "member0.bin", left);
    verify_input(inputs.get(), "member1.bin", right);
    auto current_inputs = directory_at(top.get(), "inputs");
    auto current_output = directory_at(top.get(), "frames");
    if (!same_inode(inputs_stat, facts(current_inputs.get())) ||
        !same_inode(output_stat, facts(current_output.get()))) {
        refuse("staged directory rebind detected");
    }
    const auto left_size = left.bytes.size();
    const auto right_size = right.bytes.size();
    left.file.close_checked();
    right.file.close_checked();
    current_inputs.close_checked();
    current_output.close_checked();
    inputs.close_checked();
    output.close_checked();
    top.close_checked();
    // Emit rows only after all frame and input checks. A partial stdout write
    // is not a completion; root must also independently rehash every output.
    for (unsigned level = 0U; level <= 9U; ++level) {
        if (std::printf("context-natural-l%u %zu %zu %zu %u %u\n", level, left_size, right_size, sizes[level],
                        profile_ids[level][0], profile_ids[level][1]) < 0)
            refuse("stdout write refused");
    }
    if (std::printf("context-natural-complete 10\n") < 0 || std::fflush(stdout) != 0) {
        refuse("stdout completion refused");
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::strcmp(argv[1], "--selftest") == 0)
            return selftest();
        if (argc != 2 || std::strcmp(argv[1], "--fixed-frames-directory") != 0) {
            refuse("exact staged interface required");
        }
        return run();
    } catch (const std::exception& error) {
        // Errors are actual source-owned invariant strings only, not input paths.
        (void)std::fprintf(stderr, "context-natural-refused: %s\n", error.what());
        return 1;
    }
}
