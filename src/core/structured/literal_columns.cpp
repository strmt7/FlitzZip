#include "literal_columns.hpp"
#include "numeric_transform.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

namespace flitzzip::structured {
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

// Purpose: Split a regular literal row in one delimiter scan.
// Inputs: Borrowed row bytes, admitted layout and fixed field-view storage.
// Outputs: True only for the exact field count; each view borrows the row.
bool split_row(std::string_view row, LiteralLayout layout, std::span<std::string_view> fields) {
    TokenCursor cursor(row);
    for (auto& field : fields.first(layout.fields)) {
        if (cursor.done()) {
            return false;
        }
        field = cursor.take(layout.separator);
    }
    return cursor.done();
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
    explicit LiteralWriter(std::span<char> output) : output_(output) {}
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
    void finish() const {
        if (position_ != output_.size()) {
            throw std::runtime_error("literal research decoded byte count mismatch");
        }
    }

  private:
    std::span<char> output_;
    std::size_t position_ = 0;
};

// Shared row assembler: original string tokens and compact lexical cursor
// tokens both borrow one field until the next take() call.
template <typename Column, typename Exception>
std::size_t write_rows(LiteralLayout layout, std::size_t rows, ByteView bitmap, Exception& raw,
                       std::span<Column> columns, std::span<std::byte> output) {
    LiteralWriter restored(std::span(reinterpret_cast<char*>(output.data()), output.size()));
    std::size_t regular_seen = 0U;
    for (std::size_t row = 0; row < rows; ++row) {
        if (bitmap.empty() || test_bit(bitmap, row)) {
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
    restored.finish();
    return regular_seen;
}

// All ordinary columns need only delimiter scanning and exact row accounting.
void restore_raw_rows(LiteralLayout layout, std::size_t rows, std::size_t regular, ByteView bitmap, TokenCursor& raw,
                      std::span<TokenCursor> columns, std::span<std::byte> output) {
    if (write_rows(layout, rows, bitmap, raw, columns, output) != regular || (rows != regular && !raw.done()) ||
        std::ranges::any_of(columns, [](const auto& col) { return !col.done(); })) {
        throw std::runtime_error("literal research decoded row/byte count mismatch");
    }
}

void validate_shape(LiteralLayout layout, std::size_t rows, std::size_t regular, std::size_t bitmap_size,
                    std::size_t columns, std::size_t exception_bytes, std::size_t output_size) {
    const bool exceptions = rows != regular;
    if (output_size > kBlockBytes || !valid_layout(layout) || rows == 0U || rows > kRows ||
        rows * layout.fields > kPositions || regular == 0U || regular > rows || columns != layout.fields ||
        bitmap_size != (exceptions ? (rows + 7U) / 8U : 0U) || (!exceptions && exception_bytes != 0U)) {
        throw std::runtime_error("literal research partition extent mismatch");
    }
}

struct Shape {
    std::size_t rows = 0;
    std::size_t regular = 0;
    std::array<std::size_t, kFields> column_bytes{};
    std::size_t exception_bytes = 0;
};

std::optional<Shape> measure_shape(std::string_view source, LiteralLayout layout) {
    Shape shape;
    TokenCursor rows(source);
    std::array<std::string_view, kFields> fields{};
    while (!rows.done()) {
        const auto row = rows.take();
        ++shape.rows;
        if (shape.rows > kRows || shape.rows * layout.fields > kPositions) {
            return std::nullopt;
        }
        if (split_row(row, layout, fields)) {
            for (std::size_t column = 0; column < layout.fields; ++column) {
                shape.column_bytes[column] += fields[column].size() + (shape.regular != 0U ? 1U : 0U);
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

template <typename Word> std::int64_t load_signed(const std::byte* source) {
    Word value;
    std::memcpy(&value, source, sizeof(value));
    return value;
}

std::int64_t read_signed(ByteView source) {
    if constexpr (std::endian::native == std::endian::little) {
        // A fixed-width unaligned word load avoids a byte loop per field.
        switch (source.size()) {
        case 1U:
            return load_signed<std::int8_t>(source.data());
        case 2U:
            return load_signed<std::int16_t>(source.data());
        case 4U:
            return load_signed<std::int32_t>(source.data());
        case 8U:
            return load_signed<std::int64_t>(source.data());
        default:
            throw std::runtime_error("literal research packed width differs");
        }
    } else {
        auto value = get_uint(source);
        if (source.size() < 8U && (std::to_integer<unsigned>(source.back()) & 128U) != 0U) {
            value |= std::numeric_limits<std::uint64_t>::max() << (8U * source.size());
        }
        return std::bit_cast<std::int64_t>(value);
    }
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
    if (code == 0) {
        constexpr std::array<std::string_view, 7> zero{"0", "0.0", "0.00", "0.000", "0.0000", "0.00000", "0.000000"};
        return zero[scale];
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
    std::array<std::string_view, kFields> fields{};
    std::size_t row_index = 0;
    std::size_t regular = 0;
    while (!rows.done()) {
        const auto row = rows.take();
        if (split_row(row, layout, fields)) {
            if (!result.bitmap.empty()) {
                set_bit(result.bitmap, row_index);
            }
            for (std::size_t i = 0; i < result.columns.size(); ++i) {
                append_token(result.columns[i], fields[i], regular != 0U);
            }
            ++regular;
        } else {
            append_token(result.exceptions, row, row_index > regular);
        }
        ++row_index;
    }
    return result;
}

void restore_literal_columns_into(const LiteralColumns& partition, std::span<std::byte> output) {
    validate_shape(partition.layout, partition.rows, partition.regular, partition.bitmap.size(),
                   partition.columns.size(), partition.exceptions.size(), output.size());
    std::vector<TokenCursor> columns;
    for (const auto& col : partition.columns) {
        columns.emplace_back(col);
    }
    TokenCursor raw(partition.exceptions);
    restore_raw_rows(partition.layout, partition.rows, partition.regular, partition.bitmap, raw, columns, output);
}

std::string restore_literal_columns(const LiteralColumns& partition, std::size_t source_size) {
    if (source_size > kBlockBytes) {
        throw std::runtime_error("literal research output exceeds admitted extent");
    }
    std::string restored(source_size, '\0');
    restore_literal_columns_into(partition, std::as_writable_bytes(std::span(restored)));
    return restored;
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

TokenCursor ordinary_cursor(const LiteralDecodedStream& stream, std::size_t count) {
    if (stream.lexical || count > kRows || stream.literal_bytes > kBlockBytes ||
        stream.bytes.size() != stream.literal_bytes || (count == 0U && stream.literal_bytes != 0U)) {
        throw std::runtime_error("literal research ordinary stream extent differs");
    }
    return TokenCursor(byte_text(stream.bytes));
}

// A compact lexical cursor owns inverse integer codes and only the scale/
// exception metadata, not a reconstructed column. Ordinary streams retain
// their original decoded bytes. The per-token formatting buffer is reused.
class DecodedTokens {
  public:
    DecodedTokens(LiteralDecodedStream stream, std::size_t count) : count_(count), literal_size_(stream.literal_bytes) {
        if (stream.lexical) {
            initialize_lexical(stream.bytes, *stream.lexical);
        } else {
            raw_.emplace(ordinary_cursor(stream, count_));
            // Moving the standard-allocator vector preserves the borrowed bytes.
            storage_ = std::move(stream.bytes);
        }
    }

    DecodedTokens(ByteView payload, std::size_t count, std::size_t literal_size, LexicalMode mode)
        : count_(count), literal_size_(literal_size) {
        initialize_lexical(payload, mode);
    }
    DecodedTokens(const DecodedTokens&) = delete;
    DecodedTokens& operator=(const DecodedTokens&) = delete;
    DecodedTokens(DecodedTokens&&) noexcept = default;
    DecodedTokens& operator=(DecodedTokens&&) noexcept = default;

    std::string_view take() {
        if (width_ == 0U) {
            // The row assembler checks count; the literal bytes are already exact.
            return raw_->take();
        }
        if (index_ == count_) {
            throw std::runtime_error("literal research stream token count differs");
        }
        std::string_view value;
        if (mask_size_ != 0U && test_bit(ByteView(storage_).subspan(scale_bytes_, mask_size_), index_)) {
            value = raw_->take();
            ++seen_;
        } else {
            value = lexical_token();
        }
        const auto bytes = value.size() + (index_ != 0U ? 1U : 0U);
        if (bytes > literal_size_ - consumed_) {
            throw std::runtime_error("literal research stream byte count exceeds declared extent");
        }
        consumed_ += bytes;
        ++index_;
        return value;
    }

    void finish() const {
        const bool mismatch = width_ == 0U ? count_ != 0U && !raw_->done()
                                           : index_ != count_ || consumed_ != literal_size_ ||
                                                 seen_ != exception_count_ || (exception_count_ != 0U && !raw_->done());
        if (mismatch) {
            throw std::runtime_error("literal research restored stream count differs");
        }
    }

  private:
    void initialize_lexical(ByteView payload, LexicalMode mode) {
        if (literal_size_ > kBlockBytes || count_ == 0U || count_ > kRows || payload.size() < kLexicalHeader ||
            payload.size() >= literal_size_) {
            throw std::runtime_error("literal research lexical payload extent mismatch");
        }
        scale_ = std::to_integer<std::uint8_t>(payload[0]);
        width_ = std::to_integer<std::uint8_t>(payload[1]);
        exception_count_ = static_cast<std::size_t>(get_uint(payload.subspan(2U, 4U)));
        const auto extent = count_ * width_;
        scale_bytes_ = mode == LexicalMode::MixedScale ? count_ : 0U;
        mask_size_ = exception_count_ != 0U ? (count_ + 7U) / 8U : 0U;
        const auto metadata = kLexicalHeader + extent + scale_bytes_;
        if (scale_ > 6U || (width_ != 1U && width_ != 2U && width_ != 4U && width_ != 8U) ||
            exception_count_ > count_ || metadata + mask_size_ > payload.size() ||
            (mask_size_ == 0U && payload.size() != metadata)) {
            throw std::runtime_error("literal research lexical metadata mismatch");
        }
        packed_.resize(extent);
        lexical_planes(payload.subspan(kLexicalHeader, extent), packed_, width_, true);
        const auto remaining = payload.subspan(kLexicalHeader + extent);
        storage_.assign(remaining.begin(), remaining.end());
        raw_.emplace(byte_text(ByteView(storage_).subspan(scale_bytes_ + mask_size_)));
    }

    std::string_view lexical_token() {
        auto code = read_signed(ByteView(packed_).subspan(index_ * width_, width_));
        auto original_scale = scale_;
        if (scale_bytes_ != 0U) {
            original_scale = std::to_integer<std::uint8_t>(storage_[index_]);
            if (original_scale > scale_) {
                throw std::runtime_error("literal research mixed scale outside admitted range");
            }
            if (original_scale != scale_) {
                const auto factor = kPowersTen[scale_ - original_scale];
                if (code % factor != 0) {
                    throw std::runtime_error("literal research mixed integer cannot recover original scale");
                }
                code /= factor;
            }
        }
        if (code != 0 && formatted_length_ != 0U && code == last_code_ && original_scale == last_scale_) {
            return {formatted_.data(), formatted_length_};
        }
        const auto value = format_lexical(code, original_scale, formatted_);
        if (code != 0) {
            last_code_ = code;
            last_scale_ = original_scale;
            formatted_length_ = value.size();
        }
        return value;
    }

    std::size_t count_;
    std::size_t literal_size_;
    std::size_t index_ = 0U;
    std::size_t consumed_ = 0U;
    std::uint8_t scale_ = 0U;
    std::uint8_t width_ = 0U;
    std::size_t scale_bytes_ = 0U;
    std::size_t mask_size_ = 0U;
    std::size_t exception_count_ = 0U;
    std::size_t seen_ = 0U;
    Bytes storage_;
    Bytes packed_;
    std::optional<TokenCursor> raw_;
    std::array<char, 32> formatted_{};
    std::int64_t last_code_ = 0;
    std::size_t formatted_length_ = 0U;
    std::uint8_t last_scale_ = 0U;
};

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
    DecodedTokens tokens(payload, count, literal_size, mode);
    std::string restored(literal_size, '\0');
    LiteralWriter output{std::span(restored)};
    for (std::size_t i = 0; i < count; ++i) {
        output.append(tokens.take(), i != 0U);
    }
    tokens.finish();
    output.finish();
    return restored;
}

void restore_literal_streams(LiteralLayout layout, std::size_t rows, std::size_t regular, ByteView bitmap,
                             LiteralDecodedStream exceptions, std::vector<LiteralDecodedStream> columns,
                             std::span<std::byte> output) {
    validate_shape(layout, rows, regular, bitmap.size(), columns.size(), exceptions.literal_bytes, output.size());
    if (exceptions.lexical) {
        throw std::runtime_error("literal research row exceptions must remain ordinary");
    }
    auto raw = ordinary_cursor(exceptions, rows - regular);
    if (std::ranges::none_of(columns, [](const auto& col) { return col.lexical.has_value(); })) {
        std::vector<TokenCursor> cursors;
        cursors.reserve(columns.size());
        for (const auto& column : columns) {
            cursors.push_back(ordinary_cursor(column, regular));
        }
        restore_raw_rows(layout, rows, regular, bitmap, raw, cursors, output);
        return;
    }
    std::vector<DecodedTokens> cursors;
    cursors.reserve(columns.size());
    for (auto& column : columns) {
        cursors.emplace_back(std::move(column), regular);
    }
    if (write_rows(layout, rows, bitmap, raw, std::span(cursors), output) != regular) {
        throw std::runtime_error("literal research decoded regular-row count differs");
    }
    if (rows != regular && !raw.done()) {
        throw std::runtime_error("literal research row exception count differs");
    }
    for (const auto& cursor : cursors) {
        cursor.finish();
    }
}

}  // namespace flitzzip::structured
