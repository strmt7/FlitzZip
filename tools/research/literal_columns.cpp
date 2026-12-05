#include "literal_columns.hpp"
#include "numeric_transform.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstring>
#include <utility>
#include <limits>
#include <stdexcept>

namespace flitzzip::research {
namespace {

using namespace literal_limits;
constexpr std::size_t kSample = 64U * 1024U;
constexpr std::int64_t kMaxCode = std::int64_t{1} << 52U;
constexpr std::array<char, 4> kSeparators{';', ',', '\t', '|'};
constexpr std::size_t kLexicalHeader = 6U;
constexpr std::array<std::int64_t, 7> kPowersTen{1, 10, 100, 1000, 10000, 100000, 1000000};
using Bytes = std::vector<std::byte>;
using ByteView = std::span<const std::byte>;
using Histogram = std::array<std::array<std::size_t, kFields>, kSeparators.size()>;

// A literal split always includes the final token, even when it is empty.
class TokenCursor {
  public:
    explicit TokenCursor(std::string_view text) : remaining_(text) {}
    [[nodiscard]] bool done() const {
        return done_;
    }
    [[nodiscard]] std::string_view take(char separator = '\n') {
        if (done_) {
            throw std::runtime_error("literal research missing token");
        }
        const auto end = remaining_.find(separator);
        const auto token = remaining_.substr(0, end);
        if (end == std::string_view::npos) {
            done_ = true;
        } else {
            remaining_.remove_prefix(end + 1U);
        }
        return token;
    }

  private:
    std::string_view remaining_;
    bool done_ = false;
};

struct WindowHistogram {
    Histogram counts{};
    std::size_t rows = 0;
};

// This is only a cheap conservative text screen, not an encoding detector:
// leave UTF-8 high bytes alone; ordinary LF, CR and TAB are allowed.
bool excessive_control_bytes(std::string_view window) {
    const auto limit = window.size() / 100U;
    std::size_t controls = 0;
    for (const unsigned char c : window) {
        if (c < 32U && c != '\n' && c != '\r' && c != '\t' && ++controls > limit) {
            return true;
        }
    }
    return false;
}

WindowHistogram summarize_window(std::string_view window) {
    WindowHistogram result;
    const auto first = window.find('\n');
    const auto last = window.rfind('\n');
    if (first == std::string_view::npos || first == last) {
        return result;
    }
    TokenCursor rows(window.substr(first + 1U, last - first - 1U));
    while (!rows.done()) {
        const auto row = rows.take();
        ++result.rows;
        for (std::size_t index = 0; index < kSeparators.size(); ++index) {
            const auto fields = static_cast<std::size_t>(std::ranges::count(row, kSeparators[index])) + 1U;
            if (fields <= kFields) {
                ++result.counts[index][fields - 1U];
            }
        }
    }
    return result;
}

bool valid_layout(LiteralLayout layout) {
    return layout.fields >= 2U && layout.fields <= kFields &&
           std::ranges::find(kSeparators, layout.separator) != kSeparators.end();
}

bool regular_row(std::string_view row, LiteralLayout layout) {
    return static_cast<std::size_t>(std::ranges::count(row, layout.separator)) + 1U == layout.fields;
}

void set_bit(Bytes& mask, std::size_t index) {
    mask[index / 8U] |= static_cast<std::byte>(1U << (index % 8U));
}

bool test_bit(ByteView mask, std::size_t index) {
    return (std::to_integer<unsigned>(mask[index / 8U]) & (1U << (index % 8U))) != 0U;
}

std::string_view byte_text(ByteView bytes) {
    // Avoid a null pointer even for an empty span (string_view constructor).
    return bytes.empty() ? std::string_view{}
                         : std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

void append_token(std::string& output, std::string_view token, bool separator) {
    if (token.size() + static_cast<std::size_t>(separator) > kBlockBytes - output.size()) {
        throw std::runtime_error("literal research output exceeds admitted extent");
    }
    if (separator) {
        output.push_back('\n');
    }
    output.append(token);
}

// Fixed output extent avoids rechecking string capacity and updating the
// string terminator for each field. Bounds and exact final size still apply.
class LiteralWriter {
  public:
    explicit LiteralWriter(std::size_t size) : output_(size, '\0') {}
    void append(std::string_view value, bool newline = false) {
        if (value.size() + static_cast<std::size_t>(newline) > output_.size() - position_) {
            throw std::runtime_error("literal research output exceeds admitted extent");
        }
        if (newline) {
            output_[position_++] = '\n';
        }
        if (!value.empty()) {
            std::memcpy(output_.data() + position_, value.data(), value.size());
            position_ += value.size();
        }
    }
    void delimiter(char value) {
        if (position_ == output_.size()) {
            throw std::runtime_error("literal research output exceeds admitted extent");
        }
        output_[position_++] = value;
    }
    std::string finish() {
        if (position_ != output_.size()) {
            throw std::runtime_error("literal research decoded byte count mismatch");
        }
        return std::move(output_);
    }

  private:
    std::string output_;
    std::size_t position_ = 0;
};

struct Shape {
    std::size_t rows = 0;
    std::size_t regular = 0;
    std::array<std::size_t, kFields> column_bytes{};
    std::size_t exception_bytes = 0;
};

std::optional<Shape> measure_shape(std::string_view source, LiteralLayout layout) {
    Shape shape;
    TokenCursor rows(source);
    while (!rows.done()) {
        const auto row = rows.take();
        ++shape.rows;
        if (shape.rows > kRows || shape.rows * layout.fields > kPositions) {
            return std::nullopt;
        }
        if (regular_row(row, layout)) {
            TokenCursor fields(row);
            for (std::size_t column = 0; column < layout.fields; ++column) {
                shape.column_bytes[column] += fields.take(layout.separator).size() + (shape.regular != 0U ? 1U : 0U);
            }
            ++shape.regular;
        } else {
            shape.exception_bytes += row.size() + (shape.rows - shape.regular > 1U ? 1U : 0U);
        }
    }
    if (shape.regular == 0U || shape.regular * 10U < shape.rows * 9U) {
        return std::nullopt;
    }
    return shape;
}

struct LexicalCode {
    std::int64_t code;
    std::uint8_t scale;
};

std::optional<LexicalCode> parse_lexical(std::string_view value) {
    if (value.empty() || value.size() > 24U) {
        return std::nullopt;
    }
    const bool negative = value.front() == '-';
    if (negative) {
        value.remove_prefix(1U);
    }
    const auto dot = value.find('.');
    const auto integral = value.substr(0, dot);
    const auto fraction = dot == std::string_view::npos ? std::string_view{} : value.substr(dot + 1U);
    if (integral.empty() || (integral.size() > 1U && integral.front() == '0') || fraction.size() > 6U ||
        (dot != std::string_view::npos && fraction.empty())) {
        return std::nullopt;
    }
    std::int64_t code = 0;
    for (const auto part : {integral, fraction}) {
        for (const char digit : part) {
            if (digit < '0' || digit > '9' || code > (kMaxCode - (digit - '0')) / 10) {
                return std::nullopt;
            }
            code = code * 10 + (digit - '0');
        }
    }
    if (negative && code == 0) {
        return std::nullopt;
    }
    return LexicalCode{negative ? -code : code, static_cast<std::uint8_t>(fraction.size())};
}

struct ScaleSample {
    std::array<std::size_t, 7> histogram{};
    std::size_t sampled = 0;
};

ScaleSample sample_scales(std::string_view values, std::size_t count) {
    ScaleSample result;
    const auto step = std::max<std::size_t>(1U, count / 4096U);
    TokenCursor cursor(values);
    for (std::size_t row = 0; row < count && result.sampled < 4096U; ++row) {
        const auto value = cursor.take();
        if (row % step == 0U) {
            ++result.sampled;
            if (const auto code = parse_lexical(value)) {
                ++result.histogram[code->scale];
            }
        }
    }
    return result;
}

template <LexicalMode Mode> std::optional<std::uint8_t> choose_scale(const ScaleSample& sample) {
    const auto& histogram = sample.histogram;
    const auto sampled = sample.sampled;
    if constexpr (Mode == LexicalMode::FixedScale) {
        const auto winner = std::ranges::max_element(histogram);
        if (sampled == 0U || *winner * 100U < sampled * 95U) {
            return std::nullopt;
        }
        return static_cast<std::uint8_t>(winner - histogram.begin());
    } else {
        if (sampled == 0U || std::ranges::count_if(histogram, [](std::size_t n) { return n != 0U; }) < 2) {
            return std::nullopt;
        }
        std::size_t cumulative = 0;
        for (std::uint8_t scale = 0U; scale < histogram.size(); ++scale) {
            cumulative += histogram[scale];
            if (cumulative * 100U >= sampled * 95U) {
                return scale == 0U ? std::nullopt : std::optional<std::uint8_t>{scale};
            }
        }
        return std::nullopt;
    }
}

std::uint8_t packed_width(std::int64_t low, std::int64_t high) {
    for (const auto width : {1U, 2U, 4U, 8U}) {
        const auto maximum = static_cast<std::int64_t>((std::uint64_t{1} << (width * 8U - 1U)) - 1U);
        if (low >= -maximum - 1 && high <= maximum) {
            return static_cast<std::uint8_t>(width);
        }
    }
    throw std::runtime_error("literal research integer width overflow");
}

void put_uint(std::span<std::byte> destination, std::uint64_t value) {
    for (std::size_t index = 0; index < destination.size(); ++index) {
        destination[index] = static_cast<std::byte>(value >> (index * 8U));
    }
}

std::uint64_t get_uint(ByteView source) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < source.size(); ++index) {
        value |= std::to_integer<std::uint64_t>(source[index]) << (index * 8U);
    }
    return value;
}

std::int64_t read_signed(ByteView source) {
    auto value = get_uint(source);
    if (source.size() < 8U && (std::to_integer<unsigned>(source.back()) & 128U) != 0U) {
        value |= std::numeric_limits<std::uint64_t>::max() << (8U * source.size());
    }
    return std::bit_cast<std::int64_t>(value);
}

void lexical_planes(ByteView source, std::span<std::byte> dest, std::uint8_t width, bool inverse) {
    if (width > 1U) {
        transform_numeric_bytes(source, dest, {NumericMode::DeltaShuffle, width}, inverse);
        return;
    }
    unsigned previous = 0;
    for (std::size_t index = 0; index < source.size(); ++index) {
        const auto value = std::to_integer<unsigned>(source[index]);
        if (inverse) {
            previous = (previous + ((value >> 1U) ^ (0U - (value & 1U)))) & 255U;
            dest[index] = static_cast<std::byte>(previous);
        } else {
            const auto delta = (value - previous) & 255U;
            dest[index] = static_cast<std::byte>((delta << 1U) ^ (0U - (delta >> 7U)));
            previous = value;
        }
    }
}

struct LexicalValues {
    std::vector<std::int64_t> codes;
    Bytes scales;
    Bytes exceptions;
    std::string exception_text;
    std::size_t exception_count = 0;
    std::int64_t low = 0;
    std::int64_t high = 0;
};

template <LexicalMode Mode>
std::optional<std::int64_t> normalize_lexical(const LexicalCode& value, std::uint8_t scale) {
    if constexpr (Mode == LexicalMode::FixedScale) {
        return value.scale == scale ? std::optional{value.code} : std::nullopt;
    } else {
        if (value.scale > scale) {
            return std::nullopt;
        }
        const auto factor = kPowersTen[scale - value.scale];
        if (value.code < -kMaxCode / factor || value.code > kMaxCode / factor) {
            return std::nullopt;
        }
        return value.code * factor;
    }
}

template <LexicalMode Mode>
std::optional<LexicalValues> collect_codes(std::string_view values, std::size_t count, std::uint8_t scale) {
    LexicalValues result;
    result.codes.reserve(count);
    result.exceptions.resize((count + 7U) / 8U);
    if constexpr (Mode == LexicalMode::MixedScale) {
        result.scales.reserve(count);
    }
    TokenCursor cursor(values);
    for (std::size_t index = 0; index < count; ++index) {
        const auto value = cursor.take();
        const auto parsed = parse_lexical(value);
        const auto code = parsed ? normalize_lexical<Mode>(*parsed, scale) : std::nullopt;
        if constexpr (Mode == LexicalMode::MixedScale) {
            result.scales.push_back(code ? static_cast<std::byte>(parsed->scale) : std::byte{0});
        }
        if (code) {
            result.codes.push_back(*code);
            result.low = std::min(result.low, *code);
            result.high = std::max(result.high, *code);
        } else {
            set_bit(result.exceptions, index);
            append_token(result.exception_text, value, result.exception_count != 0U);
            ++result.exception_count;
            result.codes.push_back(0);
            if (result.exception_count * 100U > count * 5U) {
                return std::nullopt;
            }
        }
    }
    if (!cursor.done()) {
        throw std::runtime_error("literal research lexical count mismatch");
    }
    return result;
}

// Canonical syntax is exactly the accepted sign, integer digits and fixed
// fractional digits. No floating conversion, locale or rounding is involved.
std::string_view format_lexical(std::int64_t code, std::uint8_t scale, std::span<char, 32> output) {
    if (code < -kMaxCode || code > kMaxCode || scale > 6U) {
        throw std::runtime_error("literal research lexical code outside range");
    }
    auto* begin = output.data();
    auto* next = begin;
    if (code < 0) {
        *next++ = '-';
    }
    auto* digits = next;
    // At most 16 magnitude digits plus sign/point/padding fit in 32 bytes.
    const auto converted = std::to_chars(digits, begin + output.size(), code < 0 ? -code : code);
    next = converted.ptr;
    if (scale != 0U) {
        const auto length = static_cast<std::size_t>(next - digits);
        if (length <= scale) {
            const auto zeros = scale - length;
            std::memmove(digits + 2U + zeros, digits, length);
            digits[0] = '0';
            digits[1] = '.';
            std::fill_n(digits + 2U, zeros, '0');
            next = digits + 2U + scale;
        } else {
            auto* dot = next - scale;
            std::memmove(dot + 1U, dot, scale);
            *dot = '.';
            ++next;
        }
    }
    return {begin, static_cast<std::size_t>(next - begin)};
}

}  // namespace

std::optional<LiteralLayout> detect_literal_layout(std::string_view source) {
    if (source.empty() || source.size() > kBlockBytes) {
        return std::nullopt;
    }
    std::array<std::string_view, 3> samples{source, {}, {}};
    std::size_t n = 1U;
    if (source.size() > 3U * kSample) {
        n = samples.size();
        samples = {source.substr(0, kSample), source.substr((source.size() - kSample) / 2U, kSample),
                   source.substr(source.size() - kSample)};
    }
    const auto selected = std::span(samples).first(n);
    if (std::ranges::all_of(selected, excessive_control_bytes)) {
        return std::nullopt;
    }
    std::array<WindowHistogram, 3> windows{};
    std::ranges::transform(selected, windows.begin(), summarize_window);
    const auto active = std::span(windows).first(n);
    if (std::ranges::any_of(active, [](const auto& window) { return window.rows < 32U; })) {
        return std::nullopt;
    }
    std::optional<LiteralLayout> winner;
    double best = 0.0;
    for (std::size_t sep = 0; sep < kSeparators.size(); ++sep) {
        for (std::size_t fields = 2U; fields <= kFields; ++fields) {
            double sum = 0.0;
            std::size_t majority = 0;
            for (const auto& window : active) {
                const auto count = window.counts[sep][fields - 1U];
                sum += static_cast<double>(count) / static_cast<double>(window.rows);
                majority += count * 10U >= window.rows * 9U ? 1U : 0U;
            }
            const auto score = sum / static_cast<double>(n);
            if (score >= 0.90 && score > best && majority > n / 2U) {
                winner = LiteralLayout{kSeparators[sep], static_cast<std::uint8_t>(fields)};
                best = score;
            }
        }
    }
    return winner;
}

std::optional<LiteralColumns> partition_literal_columns(std::string_view source, LiteralLayout layout) {
    if (source.empty() || source.size() > kBlockBytes || !valid_layout(layout)) {
        return std::nullopt;
    }
    const auto shape = measure_shape(source, layout);
    if (!shape) {
        return std::nullopt;
    }
    LiteralColumns result{layout, shape->rows, shape->regular, {}, {}, std::vector<std::string>(layout.fields)};
    if (shape->regular != shape->rows) {
        result.bitmap.resize((shape->rows + 7U) / 8U);
        result.exceptions.reserve(shape->exception_bytes);
    }
    for (std::size_t i = 0; i < layout.fields; ++i) {
        result.columns[i].reserve(shape->column_bytes[i]);
    }
    TokenCursor rows(source);
    std::size_t row_index = 0;
    std::size_t regular = 0;
    while (!rows.done()) {
        const auto row = rows.take();
        if (regular_row(row, layout)) {
            if (!result.bitmap.empty()) {
                set_bit(result.bitmap, row_index);
            }
            TokenCursor fields(row);
            for (auto& column : result.columns) {
                append_token(column, fields.take(layout.separator), regular != 0U);
            }
            ++regular;
        } else {
            append_token(result.exceptions, row, row_index > regular);
        }
        ++row_index;
    }
    return result;
}

std::string restore_literal_columns(const LiteralColumns& partition, std::size_t source_size) {
    const auto layout = partition.layout;
    const auto rows = partition.rows;
    const auto regular = partition.regular;
    const bool exceptions = rows != regular;
    if (source_size > kBlockBytes || !valid_layout(layout) || rows == 0U || rows > kRows ||
        rows * layout.fields > kPositions || regular == 0U || regular > rows ||
        partition.columns.size() != layout.fields || partition.bitmap.size() != (exceptions ? (rows + 7U) / 8U : 0U) ||
        (!exceptions && !partition.exceptions.empty())) {
        throw std::runtime_error("literal research partition extent mismatch");
    }
    std::vector<TokenCursor> columns;
    for (const auto& col : partition.columns) {
        columns.emplace_back(col);
    }
    TokenCursor raw(partition.exceptions);
    LiteralWriter restored(source_size);
    std::size_t regular_seen = 0;
    for (std::size_t row = 0; row < rows; ++row) {
        if (!exceptions || test_bit(partition.bitmap, row)) {
            for (std::size_t i = 0; i < columns.size(); ++i) {
                if (i != 0U) {
                    restored.delimiter(layout.separator);
                }
                restored.append(columns[i].take(), i == 0U && row != 0U);
            }
            ++regular_seen;
        } else {
            restored.append(raw.take(), row != 0U);
        }
    }
    if (regular_seen != regular || (exceptions && !raw.done()) ||
        std::ranges::any_of(columns, [](const auto& col) { return !col.done(); })) {
        throw std::runtime_error("literal research decoded row/byte count mismatch");
    }
    return restored.finish();
}

namespace {

template <LexicalMode Mode>
std::optional<Bytes> encode_lexical_impl(std::string_view values, std::size_t count, const ScaleSample& sample) {
    const auto scale = choose_scale<Mode>(sample);
    if (!scale) {
        return std::nullopt;
    }
    const auto selected = collect_codes<Mode>(values, count, *scale);
    if (!selected) {
        return std::nullopt;
    }
    const auto width = packed_width(selected->low, selected->high);
    const auto extent = count * width;
    const auto mask_size = selected->exception_count != 0U ? selected->exceptions.size() : 0U;
    const auto total = kLexicalHeader + extent + selected->scales.size() + mask_size + selected->exception_text.size();
    if (total >= values.size()) {
        return std::nullopt;
    }
    Bytes packed(extent);
    for (std::size_t i = 0; i < count; ++i) {
        put_uint(std::span(packed).subspan(i * width, width), static_cast<std::uint64_t>(selected->codes[i]));
    }
    Bytes result(total);
    result[0] = static_cast<std::byte>(*scale);
    result[1] = static_cast<std::byte>(width);
    put_uint(std::span(result).subspan(2U, 4U), selected->exception_count);
    lexical_planes(packed, std::span(result).subspan(kLexicalHeader, extent), width, false);
    const auto metadata = kLexicalHeader + extent;
    if constexpr (Mode == LexicalMode::MixedScale) {
        std::ranges::copy(selected->scales, result.begin() + static_cast<std::ptrdiff_t>(metadata));
    }
    if (mask_size != 0U) {
        auto out = std::span(result).subspan(metadata + selected->scales.size());
        std::ranges::copy(selected->exceptions, out.begin());
        std::ranges::copy(std::as_bytes(std::span(selected->exception_text)), out.begin() + mask_size);
    }
    return result;
}

template <LexicalMode Mode>
std::string restore_lexical_impl(ByteView payload, std::size_t count, std::size_t literal_size) {
    if (literal_size > kBlockBytes || count == 0U || count > kRows || payload.size() < kLexicalHeader ||
        payload.size() >= literal_size) {
        throw std::runtime_error("literal research lexical payload extent mismatch");
    }
    const auto scale = std::to_integer<std::uint8_t>(payload[0]);
    const auto width = std::to_integer<std::uint8_t>(payload[1]);
    const auto exception_count = get_uint(payload.subspan(2U, 4U));
    const auto extent = count * width;
    const auto scale_bytes = Mode == LexicalMode::MixedScale ? count : 0U;
    const auto metadata = kLexicalHeader + extent + scale_bytes;
    const auto mask_size = exception_count != 0U ? (count + 7U) / 8U : 0U;
    if (scale > 6U || (width != 1U && width != 2U && width != 4U && width != 8U) || exception_count > count ||
        metadata + mask_size > payload.size() || (mask_size == 0U && payload.size() != metadata)) {
        throw std::runtime_error("literal research lexical metadata mismatch");
    }
    Bytes packed(extent);
    lexical_planes(payload.subspan(kLexicalHeader, extent), packed, width, true);
    const auto scales = payload.subspan(kLexicalHeader + extent, scale_bytes);
    const auto mask = payload.subspan(metadata, mask_size);
    TokenCursor exceptions(byte_text(payload.subspan(metadata + mask_size)));
    LiteralWriter result(literal_size);
    std::array<char, 32> formatted{};
    std::size_t seen = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (mask_size != 0U && test_bit(mask, i)) {
            result.append(exceptions.take(), i != 0U);
            ++seen;
        } else {
            auto code = read_signed(ByteView(packed).subspan(i * width, width));
            auto original_scale = scale;
            if constexpr (Mode == LexicalMode::MixedScale) {
                original_scale = std::to_integer<std::uint8_t>(scales[i]);
                if (original_scale > scale) {
                    throw std::runtime_error("literal research mixed scale outside admitted range");
                }
                const auto factor = kPowersTen[scale - original_scale];
                if (code % factor != 0) {
                    throw std::runtime_error("literal research mixed integer cannot recover original scale");
                }
                code /= factor;
            }
            result.append(format_lexical(code, original_scale, formatted), i != 0U);
        }
    }
    if (seen != exception_count || (mask_size != 0U && !exceptions.done())) {
        throw std::runtime_error("literal research lexical restore count mismatch");
    }
    return result.finish();
}

}  // namespace

std::optional<Bytes> encode_lexical_column(std::string_view values, std::size_t count, LexicalMode mode) {
    if (values.empty() || values.size() > kBlockBytes || count == 0U || count > kRows) {
        return std::nullopt;
    }
    const auto sample = sample_scales(values, count);
    return mode == LexicalMode::FixedScale ? encode_lexical_impl<LexicalMode::FixedScale>(values, count, sample)
                                           : encode_lexical_impl<LexicalMode::MixedScale>(values, count, sample);
}

void visit_lexical_candidates(std::string_view values, std::size_t count, bool include_mixed,
                              const LexicalCandidateConsumer& consume) {
    if (values.empty() || values.size() > kBlockBytes || count == 0U || count > kRows) {
        return;
    }
    const auto sample = sample_scales(values, count);
    if (const auto fixed = encode_lexical_impl<LexicalMode::FixedScale>(values, count, sample)) {
        consume(LexicalMode::FixedScale, *fixed);
    }
    if (include_mixed) {
        if (const auto mixed = encode_lexical_impl<LexicalMode::MixedScale>(values, count, sample)) {
            consume(LexicalMode::MixedScale, *mixed);
        }
    }
}

std::string restore_lexical_column(ByteView payload, std::size_t count, std::size_t literal_size, LexicalMode mode) {
    return mode == LexicalMode::FixedScale
               ? restore_lexical_impl<LexicalMode::FixedScale>(payload, count, literal_size)
               : restore_lexical_impl<LexicalMode::MixedScale>(payload, count, literal_size);
}

}  // namespace flitzzip::research
