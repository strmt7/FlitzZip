#include "flzip_user_root_archive_reader.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace flitzzip::clean_user_root_snapshot::native_adapter {
namespace {
constexpr auto raw_max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
constexpr auto pseudo_process = std::numeric_limits<std::uint64_t>::max();
constexpr auto pseudo_thread = pseudo_process - 1U;
constexpr std::uint32_t token_query = 8U;
constexpr std::uint32_t normalized_nt = 2U;
constexpr std::uint32_t file_begin = 0U;
constexpr std::uint32_t file_current = 1U;
[[nodiscard]] bool ordinary(std::uint64_t h) noexcept {
    return h != 0U && h <= raw_max;
}
[[nodiscard]] bool overlap(const void* a, std::size_t an, const void* b, std::size_t bn) noexcept {
    if (an == 0U || bn == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < an : x - y < bn;
}
[[nodiscard]] bool contains(View outer, const void* inner, std::size_t n) noexcept {
    if (outer.data() == nullptr || inner == nullptr || n > outer.size())
        return false;
    const auto a = reinterpret_cast<std::uintptr_t>(outer.data()), b = reinterpret_cast<std::uintptr_t>(inner);
    return b >= a && b - a <= outer.size() - n;
}
[[nodiscard]] bool is_directory(Kind kind) noexcept {
    return kind == Kind::drive || kind == Kind::directory;
}
[[nodiscard]] std::uint64_t read64(View data, std::size_t at) noexcept {
    std::uint64_t value = 0U;
    for (std::size_t i = 0U; i < 8U; ++i)
        value |= static_cast<std::uint64_t>(std::to_integer<unsigned>(data[at + i])) << (8U * i);
    return value;
}
[[nodiscard]] Identity wire_identity(View data) noexcept {
    return {read64(data, 0U), read64(data, 8U), read64(data, 16U)};
}
}  // namespace

ArchiveReader::Guard::Guard(ArchiveReader& r) noexcept : reader(r) {
    if (reader.busy_ || reader.sticky_) {
        static_cast<void>(reader.poison());
        return;
    }
    reader.busy_ = true;
    entered = true;
}
ArchiveReader::Guard::~Guard() {
    if (entered)
        reader.busy_ = false;
}
ArchiveReaderObservation ArchiveReader::observation() const noexcept {
    ArchiveReaderObservation out{phase_, normal_, cleanup_, 0U, 0U, sticky_, resource_refused_};
    const auto count = [&](const RawSlot& s) noexcept {
        if (s.life == Life::reserved || s.life == Life::held || s.life == Life::unknown)
            ++out.live_raw;
        if (s.life == Life::reserved || s.life == Life::unknown)
            ++out.uncertain_raw;
    };
    count(process_);
    count(thread_);
    for (const auto& n : nodes_)
        count(n.owner);
    return out;
}
bool ArchiveReader::authority_valid() const noexcept {
    return contains(calls_storage_, &calls_, sizeof(NativeCalls)) &&
           !overlap(calls_storage_.data(), calls_storage_.size(), this, sizeof(*this)) &&
           !overlap(calls_storage_.data(), calls_storage_.size(), &stop_, sizeof(stop_)) &&
           !overlap(this, sizeof(*this), &stop_, sizeof(stop_));
}
bool ArchiveReader::input_alias(const void* data, std::size_t n) const noexcept {
    return overlap(data, n, this, sizeof(*this)) || overlap(data, n, &stop_, sizeof(stop_)) ||
           overlap(data, n, calls_storage_.data(), calls_storage_.size());
}
bool ArchiveReader::held(const RawSlot& s) const noexcept {
    return s.life == Life::held && ordinary(s.raw);
}
bool ArchiveReader::duplicate_raw(const RawSlot& s) const noexcept {
    const auto other = [&](const RawSlot& v) noexcept {
        return &v != &s && v.life != Life::empty && v.life != Life::closed && v.raw == s.raw;
    };
    if (other(process_) || other(thread_))
        return true;
    for (const auto& n : nodes_)
        if (other(n.owner))
            return true;
    return false;
}
bool ArchiveReader::duplicate_identity(Index i, const Identity& id) const noexcept {
    for (std::size_t j = 0U; j < plan_.count(); ++j)
        if (j != i && nodes_[j].admitted && nodes_[j].mark.identity == id)
            return true;
    return false;
}
Outcome ArchiveReader::poison() noexcept {
    sticky_ = true;
    phase_ = ArchivePhase::unknown;
    resource_refused_ = false;
    return Outcome::unknown;
}
Outcome ArchiveReader::issue() noexcept {
    if (sticky_ || !busy_)
        return poison();
    if (stop_.load(std::memory_order_relaxed) || normal_ >= max_archive_normal_calls)
        return Outcome::known_refused;
    ++normal_;
    return Outcome::known_ok;
}
Outcome ArchiveReader::retire_raw(RawSlot& s) noexcept {
    if (sticky_ || !held(s) || cleanup_ >= max_archive_cleanup_calls || duplicate_raw(s))
        return poison();
    ++cleanup_;
    s.life = Life::reserved;  // close in progress; no known retirement yet
    const auto result = calls_.close(s.raw);
    if (sticky_ || recognize_close(result) != Outcome::known_ok) {
        s.life = Life::unknown;
        return poison();
    }
    s.raw = 0U;
    s.life = Life::closed;
    return Outcome::known_ok;
}
Outcome ArchiveReader::retire_all() noexcept {
    if (sticky_ || thread_.life == Life::held || thread_.life == Life::reserved || thread_.life == Life::unknown)
        return poison();
    const auto ready = [&](const RawSlot& s) noexcept {
        return held(s) || ((s.life == Life::empty || s.life == Life::closed) && s.raw == 0U);
    };
    if (!ready(process_) || !ready(thread_))
        return poison();
    for (const auto& n : nodes_)
        if (!ready(n.owner))
            return poison();
    for (std::size_t i = nodes_.size(); i > 0U; --i) {
        auto& owner = nodes_[i - 1U].owner;
        if (held(owner) && retire_raw(owner) != Outcome::known_ok)
            return Outcome::unknown;
    }
    if (held(process_) && retire_raw(process_) != Outcome::known_ok)
        return Outcome::unknown;
    token_ready_ = false;
    mapping_ready_ = false;
    phase_ = ArchivePhase::retired;
    return Outcome::known_ok;
}
Outcome ArchiveReader::thread_gate() noexcept {
    if (thread_.life != Life::empty && thread_.life != Life::closed)
        return poison();
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    const auto pseudo = calls_.current_thread();
    if (sticky_ || pseudo != pseudo_thread)
        return poison();
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    thread_ = {0U, Life::reserved};
    const auto result = calls_.thread_token(pseudo, token_query, true);
    thread_.raw = result.raw;
    if (sticky_) {
        thread_.life = Life::unknown;
        return poison();
    }
    switch (recognize_thread_token(result.result, result.raw)) {
    case ThreadTokenShape::absent:
        thread_ = {};
        return Outcome::known_ok;
    case ThreadTokenShape::held_refuse:
        if (duplicate_raw(thread_)) {
            thread_.life = Life::unknown;
            return poison();
        }
        thread_.life = Life::held;
        return retire_raw(thread_) == Outcome::known_ok ? Outcome::known_refused : Outcome::unknown;
    case ThreadTokenShape::unknown:
        thread_.life = Life::unknown;
        return poison();
    }
    return poison();
}
TokenResult ArchiveReader::token_record() noexcept {
    if (!held(process_))
        return {poison(), {}};
    user_.fill(Byte{});
    statistics_.fill(Byte{});
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, {}};
    const auto user = calls_.token_user(process_.raw, user_);
    if (sticky_) {
        process_.life = Life::unknown;
        return {poison(), {}};
    }
    const auto ur = recognize_query(user.result, QueryKind::ordinary);
    if (ur != Outcome::known_ok) {
        if (ur == Outcome::unknown) {
            process_.life = Life::unknown;
            return {poison(), {}};
        }
        return {ur, {}};
    }
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, {}};
    const auto stats = calls_.token_statistics(process_.raw, statistics_);
    if (sticky_) {
        process_.life = Life::unknown;
        return {poison(), {}};
    }
    const auto sr = recognize_query(stats.result, QueryKind::ordinary);
    if (sr != Outcome::known_ok) {
        if (sr == Outcome::unknown) {
            process_.life = Life::unknown;
            return {poison(), {}};
        }
        return {sr, {}};
    }
    // TokenId identifies the held token object; ModifiedId is mutable.
    // A successful exact record contradicting the same-held TokenId is an
    // unknown owner, before any successor. Other known context changes
    // still follow the ordinary comparison/refusal in repeat_token().
    if (token_ready_ && stats.extent == statistics_.size() && read64(statistics_, 0U) != token_.token) {
        process_.life = Life::unknown;
        return {poison(), {}};
    }
    const auto value = decode_token(user_, user.base, user.extent, statistics_, stats.extent);
    if (value.outcome == Outcome::unknown) {
        process_.life = Life::unknown;
        return {poison(), {}};
    }
    return value;
}
Outcome ArchiveReader::repeat_token() noexcept {
    if (!token_ready_)
        return poison();
    if (const auto gate = thread_gate(); gate != Outcome::known_ok)
        return gate;
    const auto value = token_record();
    if (value.outcome != Outcome::known_ok)
        return value.outcome;
    return value.identity == token_ ? Outcome::known_ok : Outcome::known_refused;
}
Outcome ArchiveReader::repeat_map(bool initial) noexcept {
    if (!plan_.ready() || initial == mapping_ready_)
        return poison();
    const auto root = plan_.node(0U).path;
    if (root.size() != 3U)
        return poison();
    mapping_bytes_.fill(Byte{});
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    const auto result = calls_.dos_device(root[0U], mapping_bytes_);
    if (sticky_)
        return poison();
    if (result.count == 0U) {
        switch (result.error) {
        case 2U:
        case 3U:
        case 5U:
        case 50U:
        case 87U:
        case 122U:
        case 234U:
            return Outcome::known_refused;
        default:
            return poison();
        }
    }
    if (result.count < 3U || result.count > mapping_bytes_.size() / 2U)
        return Outcome::known_refused;
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    const auto type = calls_.drive_type(root[0U]);
    if (sticky_)
        return poison();
    const auto decoded = decode_device_mapping(mapping_bytes_, result.count, type);
    if (decoded.outcome != Outcome::known_ok)
        return decoded.outcome == Outcome::unknown ? poison() : decoded.outcome;
    if (initial) {
        mapping_ = decoded.value;
        mapping_ready_ = true;
        return Outcome::known_ok;
    }
    return decoded.value.name() == mapping_.name() ? Outcome::known_ok : Outcome::known_refused;
}
Outcome ArchiveReader::initialize() noexcept {
    if (const auto gate = thread_gate(); gate != Outcome::known_ok)
        return gate;
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    const auto pseudo = calls_.current_process();
    if (sticky_ || pseudo != pseudo_process)
        return poison();
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    process_ = {0U, Life::reserved};
    const auto result = calls_.process_token(pseudo, token_query);
    process_.raw = result.raw;
    if (sticky_ || recognize_process_token(result.result, result.raw) != Outcome::known_ok || duplicate_raw(process_)) {
        process_.life = Life::unknown;
        return poison();
    }
    process_.life = Life::held;
    const auto token = token_record();
    if (token.outcome != Outcome::known_ok)
        return token.outcome;
    token_ = token.identity;
    token_ready_ = true;
    return repeat_map(true);
}
Outcome ArchiveReader::query(std::uint64_t raw, FileInfo info, Output out, RecordView& view, QueryKind kind) noexcept {
    std::fill(out.begin(), out.end(), Byte{});
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    view.result = calls_.file_info(raw, info, out);
    if (sticky_)
        return poison();
    const auto admitted = recognize_query(view.result, kind);
    if (admitted == Outcome::unknown)
        return poison();
    if (admitted == Outcome::known_ok)
        view.bytes = out;
    return admitted;
}
ArchiveMarkObservation ArchiveReader::collect(Index i, const Identity* expected) noexcept {
    if (sticky_ || !mapping_ready_ || !token_ready_ || i >= plan_.count() || !held(nodes_[i].owner))
        return {poison(), {}, false};
    const auto node = plan_.node(i);
    if (i != 0U && (!held(nodes_[node.parent].owner) || !nodes_[node.parent].admitted))
        return {poison(), {}, false};
    const auto names = make_archive_names(plan_, i, mapping_);
    if (names.outcome != Outcome::known_ok)
        return {names.outcome, {}, false};
    if (i == 0U)
        if (const auto gate = repeat_map(); gate != Outcome::known_ok)
            return {gate, {}, false};
    wire_ = {};
    NodeWire w{};
    const auto raw = nodes_[i].owner.raw;
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, {}, false};
    w.file_type = calls_.file_type(raw);
    if (sticky_)
        return {poison(), {}, false};
    // A same-held prior disk object cannot become character or pipe;
    // an initial unsupported object still follows the original refusal.
    if (expected != nullptr && (w.file_type == 2U || w.file_type == 3U))
        return {poison(), {}, false};
    const auto ft = recognize_file_type(w.file_type);
    if (ft != Outcome::known_ok)
        return {ft == Outcome::unknown ? poison() : ft, {}, false};
    wire_.file_type = w.file_type;
    const auto fetch = [&](FileInfo info, Output out, RecordView& view, QueryKind kind = QueryKind::ordinary) noexcept {
        return query(raw, info, out, view, kind);
    };
    const std::array fields{std::pair{FileInfo::identity, &w.id}, std::pair{FileInfo::attributes, &w.attr},
                            std::pair{FileInfo::basic, &w.basic}, std::pair{FileInfo::standard, &w.standard},
                            std::pair{FileInfo::name, &w.filename}};
    for (const auto& field : fields) {
        Output out{};
        switch (field.first) {
        case FileInfo::identity:
            out = wire_.id;
            break;
        case FileInfo::attributes:
            out = wire_.attr;
            break;
        case FileInfo::basic:
            out = wire_.basic;
            break;
        case FileInfo::standard:
            out = wire_.standard;
            break;
        case FileInfo::name:
            out = wire_.filename;
            break;
        default:
            return {poison(), {}, false};
        }
        if (const auto gate = fetch(field.first, out, *field.second); gate != Outcome::known_ok)
            return {gate, {}, false};
        // A contradictory successful FileID on this same held raw handle
        // is uncertain ownership, not a known metadata refusal. Stop before
        // any successor query; the caller retains this exact raw slot.
        if (field.first == FileInfo::identity && expected != nullptr && wire_identity(wire_.id) != *expected)
            return {poison(), {}, false};
    }
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, {}, false};
    const auto final = calls_.final_name(raw, normalized_nt, wire_.finalname);
    if (sticky_)
        return {poison(), {}, false};
    if (final.count == 0U) {
        const auto gate = recognize_query({0, final.error}, QueryKind::ordinary);
        return {gate == Outcome::unknown ? poison() : gate, {}, false};
    }
    if (final.count >= final_name_units)
        return {Outcome::known_refused, {}, false};
    w.normalized_count = wire_.final_count = final.count;
    w.normalized_name = wire_.finalname;
    if (const auto gate = fetch(FileInfo::streams, wire_.stream, w.stream,
                                is_directory(node.kind) ? QueryKind::directory_stream : QueryKind::regular_stream);
        gate != Outcome::known_ok)
        return {gate, {}, false};
    if (is_directory(node.kind))
        if (const auto gate = fetch(FileInfo::case_sensitive, wire_.sensitive, w.case_sensitive);
            gate != Outcome::known_ok)
            return {gate, {}, false};
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, {}, false};
    const auto volume = calls_.volume(raw, wire_.fs);
    if (sticky_)
        return {poison(), {}, false};
    const auto volume_gate = recognize_query(volume.result, QueryKind::ordinary);
    if (volume_gate != Outcome::known_ok)
        return {volume_gate == Outcome::unknown ? poison() : volume_gate, {}, false};
    w.fs_name = {volume.result, wire_.fs};
    w.max_component = wire_.volume_component = volume.component;
    w.volume_flags = wire_.volume_flags = volume.flags;
    w.volume_serial32 = wire_.volume_serial = volume.serial;
    const auto parent = i == 0U ? Identity{} : nodes_[node.parent].mark.identity;
    const auto volume_id = i == 0U ? 0U : nodes_[0U].mark.identity.volume;
    const MarkInput input{node.kind, node.access, names.names.relative_name(), names.names.normalized_name(),
                          parent,    volume_id,   token_.sid.view(),           true};
    ArchiveMarkObservation result{};
    if (i == plan_.archive())
        result = decode_archive_mark(input, w);
    else {
        const auto old = decode_mark(input, w);
        result = {old.outcome, old.mark, false};
    }
    if (result.outcome == Outcome::unknown)
        return {poison(), {}, false};
    if (result.outcome != Outcome::known_ok)
        return result;
    if (i == 0U)
        if (const auto gate = repeat_map(); gate != Outcome::known_ok)
            return {gate, {}, false};
    return result;
}
Outcome ArchiveReader::current(Index i) noexcept {
    if (i >= plan_.count() || !nodes_[i].admitted)
        return poison();
    const auto mark = collect(i, &nodes_[i].mark.identity);
    if (mark.outcome == Outcome::unknown) {
        nodes_[i].owner.life = Life::unknown;
        return poison();
    }
    if (mark.outcome != Outcome::known_ok)
        return mark.outcome;
    return mark.mark == nodes_[i].mark ? Outcome::known_ok : Outcome::known_refused;
}
Outcome ArchiveReader::parent_gate(Index i) noexcept {
    if (i == 0U)
        return repeat_map();
    if (i >= plan_.count())
        return poison();
    return current(plan_.node(i).parent);
}
Outcome ArchiveReader::acquire(Index i) noexcept {
    if (i >= plan_.count() || nodes_[i].owner.life != Life::empty)
        return poison();
    if (const auto gate = repeat_token(); gate != Outcome::known_ok)
        return gate;
    if (const auto gate = parent_gate(i); gate != Outcome::known_ok)
        return gate;
    const auto parent = i == 0U ? 0U : nodes_[plan_.node(i).parent].owner.raw;
    const auto request = make_archive_request(plan_, i, parent, mapping_);
    if (request.outcome != Outcome::known_ok)
        return request.outcome;
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    auto& owner = nodes_[i].owner;
    owner = {0U, Life::reserved};
    const auto reply = calls_.open(request.request);
    owner.raw = reply.raw;
    if (sticky_) {
        owner.life = Life::unknown;
        return poison();
    }
    const auto shape = recognize_native_open(reply);
    if (shape == records::OpenShape::known_absent) {
        owner = {};
        const auto post = parent_gate(i);
        return post == Outcome::known_ok ? Outcome::known_refused : post;
    }
    if (shape != records::OpenShape::held || duplicate_raw(owner)) {
        owner.life = Life::unknown;
        return poison();
    }
    owner.life = Life::held;
    if (const auto gate = parent_gate(i); gate != Outcome::known_ok)
        return gate;
    const auto mark = collect(i);
    if (mark.outcome == Outcome::unknown) {
        owner.life = Life::unknown;
        return poison();
    }
    if (mark.resource_refused) {
        // Metadata-only classification has proved the exact record geometry;
        // inspect its bounded ID bytes for the all-ancestor exclusion. No
        // admitted Mark or archive token is produced for this file.
        if (i != plan_.archive() || duplicate_identity(i, wire_identity(wire_.id)))
            return Outcome::known_refused;
        resource_wire_ = wire_;
        const auto gate = resource_gate(i);
        if (gate != Outcome::known_ok)
            return gate;
        resource_refused_ = true;
        return Outcome::known_refused;
    }
    if (mark.outcome != Outcome::known_ok)
        return mark.outcome;
    if (duplicate_identity(i, mark.mark.identity))
        return Outcome::known_refused;
    if (const auto gate = parent_gate(i); gate != Outcome::known_ok)
        return gate;
    if (const auto gate = repeat_token(); gate != Outcome::known_ok)
        return gate;
    nodes_[i].mark = mark.mark;
    nodes_[i].admitted = true;
    return Outcome::known_ok;
}
Outcome ArchiveReader::resource_gate(Index i) noexcept {
    if (const auto gate = repeat_token(); gate != Outcome::known_ok)
        return gate;
    for (Index j = 0U; j < i; ++j)
        if (const auto gate = current(j); gate != Outcome::known_ok)
            return gate;
    const auto expected = wire_identity(resource_wire_.id);
    const auto again = collect(i, &expected);
    if (again.outcome == Outcome::unknown) {
        nodes_[i].owner.life = Life::unknown;
        return poison();
    }
    if (!again.resource_refused || again.mark != Mark{} || wire_ != resource_wire_ ||
        duplicate_identity(i, wire_identity(wire_.id)))
        return Outcome::known_refused;
    if (const auto gate = parent_gate(i); gate != Outcome::known_ok)
        return gate;
    return repeat_token();
}
Outcome ArchiveReader::full_gate() noexcept {
    if (const auto gate = repeat_token(); gate != Outcome::known_ok)
        return gate;
    for (Index i = 0U; i < plan_.count(); ++i)
        if (const auto gate = current(i); gate != Outcome::known_ok)
            return gate;
    return repeat_token();
}
cli::ArchiveReceipt ArchiveReader::refuse_open(Outcome reason, bool resource) noexcept {
    if (reason != Outcome::known_refused || sticky_)
        return {poison(), 0U, 0U};
    if (retire_all() != Outcome::known_ok)
        return {Outcome::unknown, 0U, 0U};
    return {Outcome::known_refused, 0U, 0U, resource ? cli::ArchiveRefusal::resource : cli::ArchiveRefusal::ordinary};
}
cli::ArchiveReceipt ArchiveReader::open_archive(std::string_view root, std::string_view leaf) noexcept {
    // Invalid overlapping representations are outside the callback contract;
    // refuse without touching any potentially overlapped calls/stop object.
    if (!authority_valid() || input_alias(root.data(), root.size()) || input_alias(leaf.data(), leaf.size()))
        return {};
    Guard guard(*this);
    if (!guard.entered || phase_ != ArchivePhase::unused)
        return {poison(), 0U, 0U};
    phase_ = ArchivePhase::opening;
    if (make_archive_path_plan(root, leaf, plan_, stop_) != PlanStatus::ok)
        return refuse_open(Outcome::known_refused);
    if (const auto gate = initialize(); gate != Outcome::known_ok)
        return refuse_open(gate);
    for (Index i = 0U; i < plan_.count(); ++i) {
        const auto gate = acquire(i);
        if (gate != Outcome::known_ok)
            return refuse_open(gate, resource_refused_);
    }
    if (const auto gate = full_gate(); gate != Outcome::known_ok)
        return refuse_open(gate);
    if (stop_.load(std::memory_order_relaxed))
        return refuse_open(Outcome::known_refused);
    phase_ = ArchivePhase::check1;
    return {Outcome::known_ok, archive_token, nodes_[plan_.archive()].mark.extent};
}
bool ArchiveReader::archive_held(Token owner) const noexcept {
    return plan_.ready() && owner == archive_token && held(nodes_[plan_.archive()].owner) &&
           nodes_[plan_.archive()].admitted;
}
Outcome ArchiveReader::archive_check(Token owner, std::uint64_t extent) noexcept {
    Guard guard(*this);
    if (!guard.entered || !archive_held(owner) || extent != nodes_[plan_.archive()].mark.extent)
        return poison();
    ArchivePhase next{};
    switch (phase_) {
    case ArchivePhase::check1:
        next = ArchivePhase::seek1;
        break;
    case ArchivePhase::after1:
        next = ArchivePhase::check2;
        break;
    case ArchivePhase::check2:
        next = ArchivePhase::seek2;
        break;
    case ArchivePhase::after2:
        next = ArchivePhase::complete;
        break;
    default:
        return poison();
    }
    if (const auto gate = full_gate(); gate != Outcome::known_ok)
        return gate;
    phase_ = next;
    return Outcome::known_ok;
}
Outcome ArchiveReader::archive_seek(Token owner, unsigned pass) noexcept {
    Guard guard(*this);
    if (!guard.entered || !archive_held(owner) ||
        !((pass == 1U && phase_ == ArchivePhase::seek1) || (pass == 2U && phase_ == ArchivePhase::seek2)))
        return poison();
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return gate;
    auto& slot = nodes_[plan_.archive()].owner;
    const auto value = calls_.position(slot.raw, 0, file_begin);
    if (sticky_ || value.result.value != 1 || value.cursor < 0) {
        slot.life = Life::unknown;
        return poison();
    }
    if (value.cursor != 0)
        return Outcome::known_refused;
    cursor_ = 0U;
    phase_ = pass == 1U ? ArchivePhase::read1 : ArchivePhase::read2;
    return Outcome::known_ok;
}
Read ArchiveReader::archive_read(Token owner, unsigned pass, std::size_t offset, Output out) noexcept {
    if (input_alias(out.data(), out.size()))
        return {Outcome::unknown, 0U};
    Guard guard(*this);
    if (!guard.entered || !archive_held(owner) || offset != cursor_ || out.empty() || out.data() == nullptr ||
        !((pass == 1U && phase_ == ArchivePhase::read1) || (pass == 2U && phase_ == ArchivePhase::read2)))
        return {poison(), 0U};
    const auto extent = static_cast<std::size_t>(nodes_[plan_.archive()].mark.extent);
    if (offset > extent || out.size() != (offset == extent ? 1U : std::min(scratch_bytes, extent - offset)))
        return {poison(), 0U};
    auto& slot = nodes_[plan_.archive()].owner;
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, 0U};
    const auto pre = calls_.position(slot.raw, 0, file_current);
    if (sticky_ || pre.result.value != 1 || pre.cursor < 0) {
        slot.life = Life::unknown;
        return {poison(), 0U};
    }
    const auto before = static_cast<std::uint64_t>(pre.cursor);
    if (const auto gate = admit_archive_read(offset, before, out.size(), offset == extent); gate != Outcome::known_ok)
        return {gate, 0U};
    read_.fill(Byte{});
    const auto owned = Output(read_).first(out.size());
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, 0U};
    const auto result = calls_.read_file(slot.raw, owned);
    if (sticky_) {
        slot.life = Life::unknown;
        return {poison(), 0U};
    }
    if (result.result.value != 1) {
        const auto failed =
            recognize_archive_read({offset, before, 0U, out.size(), result.extent, result.result, offset == extent});
        if (failed.outcome == Outcome::unknown) {
            slot.life = Life::unknown;
            return {poison(), 0U};
        }
        return failed;  // no post-position call on native read failure
    }
    if (result.extent > out.size()) {
        slot.life = Life::unknown;
        return {poison(), 0U};
    }
    if (const auto gate = issue(); gate != Outcome::known_ok)
        return {gate, 0U};
    const auto post = calls_.position(slot.raw, 0, file_current);
    if (sticky_ || post.result.value != 1 || post.cursor < 0) {
        slot.life = Life::unknown;
        return {poison(), 0U};
    }
    const auto receipt = recognize_archive_read({offset, before, static_cast<std::uint64_t>(post.cursor), out.size(),
                                                 result.extent, result.result, offset == extent});
    if (receipt.outcome == Outcome::unknown) {
        slot.life = Life::unknown;
        return {poison(), 0U};
    }
    if (receipt.outcome != Outcome::known_ok)
        return receipt;
    if (offset == extent)
        phase_ = pass == 1U ? ArchivePhase::after1 : ArchivePhase::after2;
    else {
        std::copy_n(owned.begin(), receipt.count, out.begin());
        cursor_ += receipt.count;
    }
    return receipt;
}
Outcome ArchiveReader::archive_close(Token owner) noexcept {
    Guard guard(*this);
    if (!guard.entered || !archive_held(owner))
        return poison();
    return retire_all();
}
cli::Entitlement ArchiveReader::entitlement() noexcept {
    // No provider is implemented in this free read-only profile. A reentrant
    // or post-acquisition request is still a sticky callback contradiction.
    if (busy_ || phase_ != ArchivePhase::unused)
        static_cast<void>(poison());
    return cli::Entitlement::unavailable;
}
cli::TransactionReceipt ArchiveReader::create(const cli::CommandPlan&, const std::atomic_bool&) noexcept {
    if (phase_ == ArchivePhase::unused && !sticky_ && !busy_)
        return {cli::TransactionTerminal::prerequisite_hold, cli::Publication::not_published, true, false};
    static_cast<void>(poison());
    return {cli::TransactionTerminal::owner_unknown, cli::Publication::not_published, false, false};
}
cli::TransactionReceipt ArchiveReader::extract(const cli::CommandPlan&, View, const raw::Manifest&,
                                               const std::atomic_bool&) noexcept {
    // The initial real executable refuses this unsupported command before
    // dispatch. No destination acquisition or fake extraction is possible.
    static_cast<void>(poison());
    return {cli::TransactionTerminal::owner_unknown, cli::Publication::not_published, false, false};
}
}  // namespace flitzzip::clean_user_root_snapshot::native_adapter
