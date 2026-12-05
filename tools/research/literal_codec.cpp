#include "literal_codec.hpp"
#include "literal_columns.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace flitzzip::research {
namespace {

using Bytes = std::vector<std::byte>;
using View = std::span<const std::byte>;
using namespace literal_limits;
constexpr std::size_t kLayoutBytes = 10U;
constexpr std::size_t kStreamBytes = 13U;
constexpr std::uint8_t kOrdinary = 0U;
constexpr std::uint8_t kLexical = 1U;
constexpr std::uint8_t kMixed = 2U;

View bytes(std::string_view value) {
    return std::as_bytes(std::span(value));
}

std::string_view chars(View data) {
    return data.empty() ? std::string_view{}
                        : std::string_view(reinterpret_cast<const char*>(data.data()), data.size());
}

void append_u32(Bytes& out, std::size_t value) {
    for (unsigned i = 0; i < 4U; ++i) {
        out.push_back(static_cast<std::byte>(value >> (8U * i)));
    }
}

struct StreamFrame {
    std::uint8_t kind;
    std::size_t literal;
    std::size_t intermediate;
    Bytes frame;
};

StreamFrame encode_stream(View source, std::size_t rows, LiteralPolicy policy, const ResearchFrameEncoder& encode) {
    StreamFrame result{kOrdinary, source.size(), source.size(), {}};
    if (source.empty()) {
        return result;
    }
    const auto baseline = encode(source);
    result.frame.assign(baseline.begin(), baseline.end());
    if (policy != LiteralPolicy::Columns) {
        const auto consider = [&](LexicalMode mode, View intermediate) {
            const auto candidate = encode(intermediate);
            if (candidate.size() < result.frame.size()) {
                const auto kind = mode == LexicalMode::FixedScale ? kLexical : kMixed;
                result = {kind, source.size(), intermediate.size(), Bytes(candidate.begin(), candidate.end())};
            }
        };
        visit_lexical_candidates(chars(source), rows, policy == LiteralPolicy::Mixed, consider);
    }
    return result;
}

bool append_stream(Bytes& output, const StreamFrame& stream, std::size_t budget) {
    if (kStreamBytes + stream.frame.size() > budget - output.size()) {
        return false;
    }
    output.push_back(static_cast<std::byte>(stream.kind));
    append_u32(output, stream.literal);
    append_u32(output, stream.intermediate);
    append_u32(output, stream.frame.size());
    output.insert(output.end(), stream.frame.begin(), stream.frame.end());
    return true;
}

class PayloadReader {
  public:
    explicit PayloadReader(View payload) : remaining_(payload) {}
    [[nodiscard]] View take(std::size_t size) {
        if (size > remaining_.size()) {
            throw std::runtime_error("literal research payload extent mismatch");
        }
        const auto result = remaining_.first(size);
        remaining_ = remaining_.subspan(size);
        return result;
    }
    [[nodiscard]] std::uint8_t u8() {
        return std::to_integer<std::uint8_t>(take(1U)[0]);
    }
    [[nodiscard]] std::uint32_t u32() {
        const auto value = take(4U);
        std::uint32_t result = 0;
        for (unsigned i = 0; i < 4U; ++i) {
            result |= std::to_integer<std::uint32_t>(value[i]) << (8U * i);
        }
        return result;
    }
    [[nodiscard]] bool done() const {
        return remaining_.empty();
    }

  private:
    View remaining_;
};

struct DecodedStream {
    std::uint8_t kind;
    std::size_t literal;
    Bytes decoded;
};

DecodedStream decode_stream(PayloadReader& reader, std::size_t budget, bool lexical,
                            const ResearchFrameDecoder& decode) {
    const auto kind = reader.u8();
    const auto literal = reader.u32();
    const auto intermediate = reader.u32();
    const auto stored = reader.u32();
    if (literal > budget || (kind == kOrdinary && intermediate != literal) ||
        (kind != kOrdinary && (!lexical || intermediate == 0U || intermediate >= literal)) || kind > kMixed ||
        ((intermediate == 0U) != (stored == 0U))) {
        throw std::runtime_error("literal research stream metadata mismatch");
    }
    const auto frame = reader.take(stored);
    Bytes decoded(intermediate);
    if (intermediate != 0U) {
        decode(frame, decoded);
    }
    return {kind, literal, std::move(decoded)};
}

std::string decode_text(PayloadReader& reader, std::size_t& budget, std::size_t rows, bool lexical,
                        const ResearchFrameDecoder& decode) {
    const auto stream = decode_stream(reader, budget, lexical, decode);
    budget -= stream.literal;
    if (stream.kind == kOrdinary) {
        return std::string(chars(stream.decoded));
    }
    const auto mode = stream.kind == kMixed ? LexicalMode::MixedScale : LexicalMode::FixedScale;
    return restore_lexical_column(stream.decoded, rows, stream.literal, mode);
}

LiteralColumns decode_layout(PayloadReader& reader) {
    const LiteralLayout layout{static_cast<char>(reader.u8()), reader.u8()};
    const auto rows = reader.u32();
    const auto regular = reader.u32();
    if (rows == 0U || rows > kRows || layout.fields < 2U || layout.fields > kFields ||
        rows * layout.fields > kPositions || regular == 0U || regular > rows || regular * 10U < rows * 9U) {
        throw std::runtime_error("literal research layout extent mismatch");
    }
    return {layout, rows, regular, {}, {}, {}};
}

}  // namespace

std::optional<Bytes> encode_literal_payload(View source, std::size_t payload_budget, LiteralPolicy policy,
                                            const ResearchFrameEncoder& encode) {
    if (source.size() > kBlockBytes || payload_budget < kLayoutBytes + 4U * kStreamBytes ||
        payload_budget > source.size()) {
        return std::nullopt;
    }
    const auto layout = detect_literal_layout(chars(source));
    if (!layout || kLayoutBytes + (layout->fields + 2U) * kStreamBytes > payload_budget) {
        return std::nullopt;
    }
    const auto partition = partition_literal_columns(chars(source), *layout);
    if (!partition) {
        return std::nullopt;
    }
    Bytes result{static_cast<std::byte>(layout->separator), static_cast<std::byte>(layout->fields)};
    append_u32(result, partition->rows);
    append_u32(result, partition->regular);
    if (!append_stream(result, encode_stream(partition->bitmap, 0U, LiteralPolicy::Columns, encode), payload_budget) ||
        !append_stream(result, encode_stream(bytes(partition->exceptions), 0U, LiteralPolicy::Columns, encode),
                       payload_budget)) {
        return std::nullopt;
    }
    for (const auto& column : partition->columns) {
        if (!append_stream(result, encode_stream(bytes(column), partition->regular, policy, encode), payload_budget)) {
            return std::nullopt;
        }
    }
    return result;
}

void decode_literal_payload(View payload, std::span<std::byte> output, const ResearchFrameDecoder& decode) {
    if (output.size() > kBlockBytes || payload.size() >= output.size()) {
        throw std::runtime_error("literal research record extent mismatch");
    }
    PayloadReader reader(payload);
    auto partition = decode_layout(reader);
    auto budget = output.size();
    const auto mask_size = partition.rows == partition.regular ? 0U : (partition.rows + 7U) / 8U;
    auto mask = decode_stream(reader, mask_size, false, decode);
    if (mask.literal != mask_size) {
        throw std::runtime_error("literal research bitmap extent mismatch");
    }
    partition.bitmap = std::move(mask.decoded);
    partition.exceptions = decode_text(reader, budget, partition.rows - partition.regular, false, decode);
    for (std::size_t i = 0; i < partition.layout.fields; ++i) {
        partition.columns.push_back(decode_text(reader, budget, partition.regular, true, decode));
    }
    if (!reader.done()) {
        throw std::runtime_error("literal research record has extra bytes");
    }
    const auto restored = restore_literal_columns(partition, output.size());
    std::ranges::copy(bytes(restored), output.begin());
}

}  // namespace flitzzip::research
