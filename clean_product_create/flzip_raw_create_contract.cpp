#include "flzip_raw_create.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace c = flitzzip::clean_raw_v1_create;
namespace raw = flitzzip::clean_raw_v1_multi;
using c::Outcome;
using c::Phase;
using c::Status;
using Bytes = std::vector<raw::Byte>;

void require(bool ok, const char* text) {
    if (!ok) {
        std::cerr << "CLEAN_CREATE_CONTRACT " << text << '\n';
        std::exit(1);
    }
}
const c::Parent source_root{{1U, 0U, 100U}, 100U, true, true, false};
const c::Parent destination_root{{2U, 0U, 200U}, 200U, true, true, true};
constexpr std::string_view final_leaf = "output.flzip";
struct Item {
    std::string path;
    Bytes bytes;
    c::Identity identity{};
};
using Fixture = std::vector<Item>;
Fixture fixture(std::vector<std::pair<std::string, std::size_t>> specs) {
    Fixture value;
    for (std::size_t i = 0U; i < specs.size(); ++i) {
        Item item{std::move(specs[i].first), Bytes(specs[i].second), {1U, 17U, i + 1U}};
        for (std::size_t j = 0U; j < item.bytes.size(); ++j)
            item.bytes[j] = static_cast<raw::Byte>((17U * j + 31U * i + 9U) & 255U);
        value.push_back(std::move(item));
    }
    return value;
}
std::vector<c::ExpectedSource> roster(const Fixture& value) {
    std::vector<c::ExpectedSource> result;
    for (const auto& item : value)
        result.push_back({item.path, item.bytes.size(), item.identity});
    return result;
}
Bytes oracle(const Fixture& value) {
    std::vector<raw::InputMember> input;
    for (const auto& item : value)
        input.push_back({item.path, item.bytes});
    auto packed = raw::pack(input);
    require(packed.status == raw::Status::ok, "oracle pack");
    return std::move(packed.archive);
}
bool equal_bytes(raw::View a, raw::View b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), b.end());
}

enum class Fault {
    none,
    bad_open_identity,
    duplicate_open_token,
    refused_open_changed,
    short_read,
    long_read,
    no_eof,
    changed_source,
    bad_staging_identity,
    refused_begin_changed,
    short_write,
    long_write,
    changed_staging,
    foreign_before,
    foreign_on_publish,
    malformed_publish,
    changed_published
};

class Fake final : public c::Backend {
  public:
    explicit Fake(const Fixture& value, c::Parent src = source_root, c::Parent dst = destination_root)
        : value_(value), source_(src), destination_(dst), staging_data_(raw::max_complete) {}

    std::size_t unknown_at{};
    std::size_t refuse_at{};
    std::size_t rollback_unknown_at{};
    std::size_t rollback_refuse_at{};
    std::size_t stop_at{};
    Fault fault{Fault::none};
    std::array<Phase, c::max_backend_calls> trace{};
    std::size_t calls{};
    std::size_t polls{};
    std::size_t source_count{};
    std::size_t closed_count{};
    std::size_t erases{};
    std::size_t publications{};
    bool staging_exists{};
    bool staging_held{};
    bool final_exists{};
    bool final_is_ours{};
    bool no_more{};
    bool deletion_pending{};
    bool before_publish_verified{};
    bool after_publish_verified{};
    bool prior_foreign{};
    std::size_t stored{};
    [[nodiscard]] raw::View saved() const {
        return raw::View(staging_data_).first(stored);
    }

    bool stop_requested() noexcept override {
        require(!no_more && polls < c::max_stop_polls, "unexpected poll");
        ++polls;
        return stop_at != 0U && polls == stop_at;
    }
    Outcome open_source(const c::Parent& parent, const c::SourceRecord& record, c::Owner& owner) noexcept override {
        require(parent.identity == source_.identity && parent.lease == source_.lease && !staging_exists &&
                    owner == c::Owner{},
                "source authority");
        const auto i = find(record.identity);
        require(record.name() == value_[i].path && record.extent == value_[i].bytes.size() && !held_[i],
                "source record");
        const auto code = operation(Phase::open_source);
        if (code != Outcome::known_ok)
            return code;
        if (fault == Fault::refused_open_changed && calls == 1U) {
            owner = {record.identity, 1000U + i};
            return Outcome::known_refused;
        }
        owner = {record.identity, 1000U + i};
        held_[i] = true;
        stack_[source_count++] = i;
        if (fault == Fault::bad_open_identity && calls == 1U)
            ++owner.identity.low;
        if (fault == Fault::duplicate_open_token && calls == 2U)
            owner.token = 1000U + stack_[0];
        return code;
    }
    c::ReadReceipt read_source(const c::Owner& owner, raw::Output bytes) noexcept override {
        const auto i = held_index(owner);
        const auto code = operation(Phase::read_source);
        if (code != Outcome::known_ok)
            return {code, 0U, false};
        require(bytes.size() == value_[i].bytes.size() && !staging_exists, "read extent");
        std::copy(value_[i].bytes.begin(), value_[i].bytes.end(), bytes.begin());
        if (fault == Fault::short_read && !bytes.empty())
            return {code, bytes.size() - 1U, true};
        if (fault == Fault::long_read)
            return {code, bytes.size() + 1U, true};
        if (fault == Fault::no_eof)
            return {code, bytes.size(), false};
        return {code, bytes.size(), true};
    }
    Outcome verify_source(const c::Owner& owner, raw::View bytes) noexcept override {
        const auto i = held_index(owner);
        const auto code = operation(Phase::verify_source);
        if (code != Outcome::known_ok)
            return code;
        require(equal_bytes(bytes, value_[i].bytes), "source exact original read");
        if (fault == Fault::changed_source && !bytes.empty()) {
            // Model a changed byte on the same held file; no count change.
            const auto changed = value_[i].bytes.front() ^ raw::Byte{1};
            return changed == bytes.front() ? code : Outcome::known_refused;
        }
        return code;
    }
    Outcome close_source(const c::Owner& owner) noexcept override {
        const auto i = held_index(owner);
        require(source_count > 0U && stack_[source_count - 1U] == i, "source reverse close");
        const auto code = operation(Phase::close_source);
        if (code == Outcome::known_ok) {
            held_[i] = false;
            --source_count;
            ++closed_count;
        }
        return code;
    }
    Outcome begin_staging(const c::Parent& parent, std::string_view leaf, c::Owner& owner) noexcept override {
        require(parent.identity == destination_.identity && parent.lease == destination_.lease && leaf == final_leaf &&
                    owner == c::Owner{} && source_count == 0U && closed_count == value_.size() && !staging_exists,
                "begin after source retirement");
        const auto code = operation(Phase::begin_staging);
        if (code != Outcome::known_ok)
            return code;
        owner = {{parent.identity.volume, 29U, 500U}, 5000U};
        if (fault == Fault::refused_begin_changed)
            return Outcome::known_refused;
        stage_owner_ = owner;
        staging_exists = true;
        staging_held = true;
        if (fault == Fault::bad_staging_identity)
            owner.identity = parent.identity;
        if (fault == Fault::foreign_before) {
            final_exists = true;
            prior_foreign = true;
        }
        return code;
    }
    c::WriteReceipt write_once(const c::Owner& owner, raw::View bytes) noexcept override {
        exact_staging(owner);
        const auto code = operation(Phase::write_staging);
        if (code != Outcome::known_ok)
            return {code, 0U};
        require(bytes.size() <= staging_data_.size() && raw::verify_all(bytes) == raw::Status::ok,
                "complete archive before write");
        stored = bytes.size();
        std::copy(bytes.begin(), bytes.end(), staging_data_.begin());
        if (fault == Fault::short_write)
            return {code, stored - 1U};
        if (fault == Fault::long_write)
            return {code, stored + 1U};
        return {code, stored};
    }
    Outcome flush(const c::Owner& owner) noexcept override {
        exact_staging(owner);
        return operation(Phase::flush_staging);
    }
    Outcome verify_staging(const c::Owner& owner, raw::View expected) noexcept override {
        exact_staging(owner);
        const auto code = operation(Phase::verify_staging);
        if (code != Outcome::known_ok)
            return code;
        if (fault == Fault::changed_staging)
            staging_data_[0] ^= raw::Byte{1};
        return equal_bytes(saved(), expected) ? code : Outcome::known_refused;
    }
    Outcome prepublish(const c::Parent& parent, const c::Owner& owner, std::string_view leaf,
                       raw::View expected) noexcept override {
        exact_staging(owner);
        require(parent.identity == destination_.identity && leaf == final_leaf, "prepublish parent");
        const auto code = operation(Phase::prepublish);
        if (code != Outcome::known_ok)
            return code;
        if (final_exists || !equal_bytes(saved(), expected))
            return Outcome::known_refused;
        before_publish_verified = true;
        return code;
    }
    c::PublishReceipt publish_no_replace(const c::Parent& parent, const c::Owner& owner,
                                         std::string_view leaf) noexcept override {
        exact_staging(owner);
        require(parent.identity == destination_.identity && leaf == final_leaf && before_publish_verified,
                "publish requires separate verification");
        const auto code = operation(Phase::publish);
        if (code != Outcome::known_ok)
            return {code, false, false, code == Outcome::known_refused};
        if (fault == Fault::foreign_on_publish) {
            final_exists = true;
            prior_foreign = true;
        }
        if (final_exists)
            return {Outcome::known_refused, false, false, true};
        final_exists = true;
        final_is_ours = true;
        staging_exists = false;
        ++publications;
        if (fault == Fault::malformed_publish)
            return {Outcome::known_ok, false, true, false};
        return {code, true, true, false};
    }
    Outcome verify_published(const c::Parent& parent, const c::Owner& owner, std::string_view leaf,
                             raw::View expected) noexcept override {
        require(owner == stage_owner_ && staging_held && !staging_exists && final_is_ours &&
                    parent.identity == destination_.identity && leaf == final_leaf,
                "published identity");
        const auto code = operation(Phase::verify_published);
        if (code != Outcome::known_ok)
            return code;
        if (fault == Fault::changed_published)
            staging_data_[0] ^= raw::Byte{1};
        if (!equal_bytes(saved(), expected))
            return Outcome::known_refused;
        after_publish_verified = true;
        return code;
    }
    Outcome close_staging(const c::Owner& owner) noexcept override {
        require(owner == stage_owner_ && staging_held, "staging close authority");
        const bool published = final_is_ours;
        require(published ? after_publish_verified : deletion_pending, "close phase");
        const auto code = operation(published ? Phase::close_published : Phase::close_staging);
        if (code == Outcome::known_ok) {
            staging_held = false;
            if (deletion_pending)
                staging_exists = false;
        }
        return code;
    }
    Outcome erase_staging(const c::Parent& parent, const c::Owner& owner) noexcept override {
        exact_staging(owner);
        require(!final_is_ours && parent.identity == destination_.identity, "no final erase");
        const auto code = operation(Phase::erase_staging);
        if (code == Outcome::known_ok) {
            ++erases;
            deletion_pending = true;
        }
        return code;
    }
    Outcome verify_absent(const c::Parent& parent, const c::Owner& owner) noexcept override {
        require(parent.identity == destination_.identity && owner == stage_owner_ && !staging_held && !staging_exists &&
                    !final_is_ours && final_exists == prior_foreign && deletion_pending,
                "exact rollback absence");
        return operation(Phase::verify_absent);
    }

  private:
    const Fixture& value_;
    c::Parent source_;
    c::Parent destination_;
    Bytes staging_data_;
    c::Owner stage_owner_{};
    std::array<bool, raw::max_members> held_{};
    std::array<std::size_t, raw::max_members> stack_{};
    Outcome operation(Phase phase) noexcept {
        require(!no_more && calls < trace.size(), "operation after unknown or cap");
        trace[calls++] = phase;
        if (calls == unknown_at || calls == rollback_unknown_at) {
            no_more = true;
            return Outcome::unknown;
        }
        if (calls == refuse_at || calls == rollback_refuse_at)
            return Outcome::known_refused;
        return Outcome::known_ok;
    }
    std::size_t find(c::Identity identity) const noexcept {
        for (std::size_t i = 0U; i < value_.size(); ++i) {
            if (identity == value_[i].identity)
                return i;
        }
        require(false, "unknown source identity");
        return 0U;
    }
    std::size_t held_index(const c::Owner& owner) const noexcept {
        const auto i = find(owner.identity);
        require(held_[i] && owner.token == 1000U + i, "held source identity");
        return i;
    }
    void exact_staging(const c::Owner& owner) const noexcept {
        require(owner == stage_owner_ && staging_exists && staging_held && !final_is_ours, "exact held staging");
    }
};

Status run(Fake& backend, c::State& state, const Fixture& value, const c::Parent& src = source_root,
           const c::Parent& dst = destination_root) {
    const auto expected = roster(value);
    const auto result = c::create(backend, state, expected, src, dst, final_leaf);
    require(state.calls() == backend.calls && state.polls() == backend.polls, "count conservation");
    const auto before = backend.calls;
    const auto polls_before = backend.polls;
    require(c::create(backend, state, expected, src, dst, final_leaf) == result && backend.calls == before &&
                backend.polls == polls_before,
            "terminal no reuse");
    return result;
}
void success(Fake& backend, c::State& state, const Fixture& value) {
    require(state.status() == Status::committed && state.published() && state.full_verified() &&
                state.verified_members() == value.size(),
            "full plus individual verified");
    require(backend.final_is_ours && backend.final_exists && !backend.staging_exists && !backend.staging_held &&
                backend.source_count == 0U && backend.closed_count == value.size() && backend.publications == 1U &&
                backend.erases == 0U && backend.after_publish_verified,
            "known publication and close");
    require(state.calls() == 4U * value.size() + 8U && state.polls() == 4U * value.size() + 6U, "successful bounds");
    const auto packed = oracle(value);
    require(equal_bytes(backend.saved(), packed) && state.archive_extent() == packed.size(),
            "complete canonical archive exact");
    for (const auto& slot : state.source_slots())
        require(slot.life == c::Life::closed, "all source slots retired");
}
Fixture maximum_fixture() {
    std::vector<std::pair<std::string, std::size_t>> specs;
    for (std::size_t i = 0U; i < raw::max_members; ++i) {
        const auto path = std::string("p") + (i < 10U ? "0" : "") + std::to_string(i) + ".bin";
        specs.emplace_back(path, i < 16U ? raw::max_member : 0U);
    }
    return fixture(std::move(specs));
}
void positive_cases() {
    auto singleton = fixture({{"fixture.bin", 5U}});
    singleton[0].bytes = {raw::Byte{0}, raw::Byte{1}, raw::Byte{2}, raw::Byte{3}, raw::Byte{255}};
    constexpr std::array<unsigned char, 105U> golden{
        {0x00, 0x01, 0x02, 0x03, 0xff, 0x53, 0x55, 0x5a, 0x50, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0b,
         0x00, 0x66, 0x69, 0x78, 0x74, 0x75, 0x72, 0x65, 0x2e, 0x62, 0x69, 0x6e, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x58, 0xf8, 0x35, 0x7b, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x53, 0x55, 0x5a, 0x46, 0x01, 0x00, 0x00, 0x00, 0x05,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}};
    {
        Fake backend(singleton);
        c::State state;
        require(run(backend, state, singleton) == Status::committed, "singleton");
        success(backend, state, singleton);
        require(state.archive_extent() == golden.size(), "golden extent");
        for (std::size_t i = 0U; i < golden.size(); ++i)
            require(std::to_integer<unsigned char>(backend.saved()[i]) == golden[i], "golden exact");
    }
    const auto empty = fixture({{"empty", 0U}});
    const auto three = fixture({{"z.bin", 257U}, {"dir/a.bin", 0U}, {"dir/b.bin", 1U}});
    const auto nested = fixture({{"a/b/c/d/e/f/g/h", 12U}});
    const auto long_path =
        std::string(60U, 'a') + "/" + std::string(60U, 'b') + "/" + std::string(60U, 'c') + "/" + std::string(57U, 'd');
    const auto max_path = fixture({{long_path, 31U}});
    const auto maximum = maximum_fixture();
    for (const Fixture* value : {&empty, &three, &nested, &max_path, &maximum}) {
        Fake backend(*value);
        c::State state;
        require(run(backend, state, *value) == Status::committed, "bounded positive");
        success(backend, state, *value);
    }
    {
        Fake backend(three);
        c::State state;
        auto reversed = roster(three);
        std::reverse(reversed.begin(), reversed.end());
        require(c::create(backend, state, reversed, source_root, destination_root, final_leaf) == Status::committed,
                "input order reversal");
        success(backend, state, three);
    }
    {
        auto same = source_root;
        same.private_staging = true;
        Fake backend(three, source_root, same);
        c::State state;
        require(run(backend, state, three, source_root, same) == Status::committed, "same root exact lease");
        success(backend, state, three);
    }
}

void preflight_case(const Fixture& value, std::vector<c::ExpectedSource> expected, Status wanted,
                    c::Parent src = source_root, c::Parent dst = destination_root, std::string_view leaf = final_leaf) {
    Fake backend(value, src, dst);
    c::State state;
    require(c::create(backend, state, expected, src, dst, leaf) == wanted && backend.calls == 0U && backend.polls == 0U,
            "preflight zero backend calls");
}
std::size_t preflight_cases() {
    const auto value = fixture({{"a.bin", 1U}, {"b.bin", 2U}});
    const auto good = roster(value);
    std::size_t count = 0U;
    const auto reject = [&](std::vector<c::ExpectedSource> expected, Status wanted, c::Parent src = source_root,
                            c::Parent dst = destination_root, std::string_view leaf = final_leaf) {
        preflight_case(value, std::move(expected), wanted, src, dst, leaf);
        ++count;
    };
    reject({}, Status::count);
    reject(std::vector<c::ExpectedSource>(65U, good[0]), Status::count);
    auto r = good;
    r[0].extent = raw::max_member + 1U;
    reject(r, Status::extent);
    r.clear();
    for (std::size_t i = 0U; i < 17U; ++i)
        r.push_back({"x", i < 16U ? raw::max_member : 4096U, {1U, 31U, i + 1U}});
    reject(r, Status::extent);
    const auto long_segment = std::string(64U, 'a');
    constexpr std::array<std::string_view, 8U> bad_paths{
        {"", ".", "a/../b", "a\\b", "C:x", "a.", "CON", "a/b/c/d/e/f/g/h/i"}};
    for (const auto bad : bad_paths) {
        r = good;
        r[0].path = bad;
        reject(r, Status::path);
    }
    r = good;
    r[0].path = long_segment;
    reject(r, Status::path);
    for (const auto& pair :
         {std::pair{"a", "a"}, std::pair{"A", "a"}, std::pair{"a", "a/b"}, std::pair{"Folder/a", "folder/b"}}) {
        r = good;
        r[0].path = pair.first;
        r[1].path = pair.second;
        reject(r, Status::conflict);
    }
    reject(good, Status::path, source_root, destination_root, "a/b");
    reject(good, Status::path, source_root, destination_root, "");
    auto src = source_root;
    src.identity.volume = 0U;
    reject(good, Status::parent, src);
    src = source_root;
    src.identity.low = 0U;
    reject(good, Status::parent, src);
    src = source_root;
    src.lease = 0U;
    reject(good, Status::parent, src);
    src = source_root;
    src.no_reparse = false;
    reject(good, Status::parent, src);
    src = source_root;
    src.ordinary_directory = false;
    reject(good, Status::parent, src);
    auto dst = destination_root;
    dst.private_staging = false;
    reject(good, Status::parent, source_root, dst);
    dst = source_root;
    dst.private_staging = true;
    r = good;
    r[0].path = "OUTPUT.FLZIP/member";
    reject(r, Status::conflict, source_root, dst);
    ++dst.lease;
    reject(good, Status::parent, source_root, dst);
    r = good;
    r[0].identity.volume = 3U;
    reject(r, Status::identity);
    r = good;
    r[0].identity = {1U, 0U, 0U};
    reject(r, Status::identity);
    r = good;
    r[1].identity = r[0].identity;
    reject(r, Status::identity);
    r = good;
    r[0].identity = source_root.identity;
    reject(r, Status::identity);
    return count;
}

void cuts() {
    const auto value = fixture({{"a", 9U}, {"b", 17U}, {"c", 1U}});
    for (std::size_t at = 1U; at <= 20U; ++at) {
        Fake backend(value);
        c::State state;
        backend.unknown_at = at;
        const auto expected = at == 18U   ? Status::publication_unknown
                              : at == 19U ? Status::published_integrity_unknown
                              : at == 20U ? Status::published_close_unknown
                                          : Status::unknown;
        require(run(backend, state, value) == expected && backend.calls == at && backend.erases == 0U &&
                    state.published() == (at > 18U),
                "unknown cut sticky");
    }
    for (std::size_t at = 1U; at <= 20U; ++at) {
        Fake backend(value);
        c::State state;
        backend.refuse_at = at;
        const auto expected = at >= 10U && at <= 12U ? Status::unknown
                              : at == 19U            ? Status::published_integrity_unknown
                              : at == 20U            ? Status::published_close_unknown
                                                     : Status::known_abort;
        require(run(backend, state, value) == expected, "known refusal cut");
        if (expected == Status::known_abort)
            require(!backend.staging_exists && !backend.staging_held && backend.source_count == 0U &&
                        !backend.final_is_ours,
                    "complete known abort");
        else
            require(backend.calls == at && backend.erases == 0U, "terminal refusal no successor");
    }
    for (std::size_t at = 1U; at <= 18U; ++at) {
        Fake backend(value);
        c::State state;
        backend.stop_at = at;
        const auto expected = at == 1U ? Status::stopped_no_io : Status::known_abort;
        require(run(backend, state, value) == expected && backend.polls == at && backend.source_count == 0U &&
                    !backend.final_is_ours && !backend.staging_held,
                "stop before publication");
    }
    for (std::size_t at = 19U; at <= 21U; ++at) {
        for (const bool unknown : {false, true}) {
            Fake backend(value);
            c::State state;
            backend.refuse_at = 18U;
            if (unknown)
                backend.rollback_unknown_at = at;
            else
                backend.rollback_refuse_at = at;
            const auto expected = unknown || at == 20U ? Status::unknown : Status::abort_incomplete;
            require(run(backend, state, value) == expected && backend.calls == at && !backend.final_is_ours,
                    "rollback cut no retry");
        }
    }
    const auto maximum = maximum_fixture();
    Fake backend(maximum);
    c::State state;
    backend.refuse_at = 262U;
    require(run(backend, state, maximum) == Status::known_abort && backend.calls == 265U && backend.polls == 262U &&
                backend.erases == 1U && !backend.final_exists && !backend.staging_held,
            "maximum rollback exact");
}
std::size_t malformed() {
    const auto value = fixture({{"a", 9U}, {"b", 17U}, {"c", 1U}});
    const std::array<std::pair<Fault, Status>, 16U> cases{{
        {Fault::bad_open_identity, Status::unknown},
        {Fault::duplicate_open_token, Status::unknown},
        {Fault::refused_open_changed, Status::unknown},
        {Fault::short_read, Status::known_abort},
        {Fault::long_read, Status::unknown},
        {Fault::no_eof, Status::known_abort},
        {Fault::changed_source, Status::known_abort},
        {Fault::bad_staging_identity, Status::unknown},
        {Fault::refused_begin_changed, Status::unknown},
        {Fault::short_write, Status::known_abort},
        {Fault::long_write, Status::unknown},
        {Fault::changed_staging, Status::known_abort},
        {Fault::foreign_before, Status::known_abort},
        {Fault::foreign_on_publish, Status::known_abort},
        {Fault::malformed_publish, Status::publication_unknown},
        {Fault::changed_published, Status::published_integrity_unknown},
    }};
    for (const auto& item : cases) {
        Fake backend(value);
        c::State state;
        backend.fault = item.first;
        require(run(backend, state, value) == item.second, "malformed receipt");
        if (item.second == Status::known_abort)
            require(backend.source_count == 0U && !backend.staging_exists && !backend.staging_held &&
                        !backend.final_is_ours,
                    "known malformed abort");
        else
            require(backend.erases == 0U, "no unknown rollback");
        if (item.first == Fault::foreign_before || item.first == Fault::foreign_on_publish)
            require(backend.final_exists && !backend.final_is_ours, "foreign untouched");
        if (item.first == Fault::malformed_publish || item.first == Fault::changed_published)
            require(backend.final_exists && backend.final_is_ours, "published never erased");
    }
    return cases.size();
}
}  // namespace

int main() {
    positive_cases();
    const auto preflight = preflight_cases();
    cuts();
    const auto bad = malformed();
    std::cout << "ZIP_CLEAN_RAW_CREATE_CONTRACT PASS positive=8 unknownCuts=20 knownCuts=20 stopCuts=18 "
              << "rollbackCuts=6 maxSuccess=264 maxRollback=265 maxPolls=262 preflight=" << preflight
              << " malformed=" << bad << " golden=1 logicalCap=1048576 native=0 legacy=0\n";
}
