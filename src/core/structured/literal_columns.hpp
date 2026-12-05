#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace flitzzip::structured {

namespace literal_limits {
inline constexpr std::size_t kBlockBytes = 8U * 1024U * 1024U;
inline constexpr std::size_t kRows = 500000U;
inline constexpr std::size_t kPositions = 3000000U;
inline constexpr std::size_t kFields = 32U;
}  // namespace literal_limits

enum class LexicalMode : std::uint8_t { FixedScale, MixedScale };

struct LiteralLayout {
    char separator;
    std::uint8_t fields;
    friend bool operator==(LiteralLayout, LiteralLayout) = default;
};

// Newline-separated columns, with irregular rows retained as literal bytes.
// All strings are binary-safe; separators are not interpreted as CSV syntax.
struct LiteralColumns {
    LiteralLayout layout;
    std::size_t rows = 0;
    std::size_t regular = 0;
    std::vector<std::byte> bitmap;
    std::string exceptions;
    std::vector<std::string> columns;
};

// Purpose: Find a stable literal row layout in an untyped block.
// Inputs: Immutable bytes up to 8 MiB. Up to three 64 KiB probes exclude
// boundary rows. Reject only when every probe has excessive non-line control
// bytes. Candidate separators: semicolon, comma, tab and pipe.
// Outputs: A 2-32-field layout if at least 90% of complete sampled rows agree
// in aggregate and on a majority of windows; otherwise no candidate.
[[nodiscard]] std::optional<LiteralLayout> detect_literal_layout(std::string_view source);

// Purpose: Partition original bytes into independent literal column streams.
// Inputs: Immutable block up to 8 MiB and admitted layout. At most 500,000
// rows and 3,000,000 field positions; at least 90% regular rows required.
// Outputs: Exact reversible partition or no candidate. Original LF and CRLF,
// empty fields, quoted separators and irregular rows remain byte-for-byte.
[[nodiscard]] std::optional<LiteralColumns> partition_literal_columns(std::string_view source, LiteralLayout layout);

// Purpose: Reassemble a decoded literal partition independently of its encoder.
// Inputs: Decoded column streams, row bitmap, exception stream and exact
// original size. Output is limited to the admitted 8 MiB extent.
// Outputs: Original bytes; throws if row/field accounting disagrees.
[[nodiscard]] std::string restore_literal_columns(const LiteralColumns& partition, std::size_t source_size);

// Purpose: Reassemble literal rows directly into caller-owned decoded storage.
// Inputs: Previously decoded partition and disjoint exact output span.
// Outputs: Writes every original byte without a second full-block allocation;
// throws if row/field or byte accounting differs.
void restore_literal_columns_into(const LiteralColumns& partition, std::span<std::byte> output);

// One decoded ordinary stream or compact lexical intermediate. The latter
// keeps its exact original byte extent and the recorded spelling mode.
struct LiteralDecodedStream {
    std::vector<std::byte> bytes;
    std::size_t literal_bytes;
    std::optional<LexicalMode> lexical;
};

// Purpose: Reassemble rows without materializing then reparsing lexical strings.
// Inputs: Admitted layout/counts, borrowed bitmap, owned decoded streams and
// caller-owned exact output. Lexical streams retain compact codes/exceptions.
// Outputs: Writes original bytes directly, checking each stream's token/byte
// count; no reconstructed full column or second output block is allocated.
void restore_literal_streams(LiteralLayout layout, std::size_t rows, std::size_t regular,
                             std::span<const std::byte> bitmap, LiteralDecodedStream exceptions,
                             std::vector<LiteralDecodedStream> columns, std::span<std::byte> output);

// Purpose: Try exact canonical decimal text coding on a single column.
// Inputs: Literal newline-separated values and their exact count (not a CSV
// parser). Scale 0-6; mixed mode retains original scale per value and only
// normalizes its exact integer code. Unrepresentable strings remain raw.
// Outputs: A compact integer/delta-plane intermediate with raw exceptions if
// at least 95% of sampled and full values qualify; otherwise no candidate.
[[nodiscard]] std::optional<std::vector<std::byte>> encode_lexical_column(std::string_view values, std::size_t count,
                                                                          LexicalMode mode = LexicalMode::FixedScale);

// Purpose: Share one bounded scale sample between fixed and mixed candidates.
// Inputs: Literal column/count, whether to also consider mixed scales, and
// a synchronous consumer. Each borrowed intermediate expires on return.
// Outputs: Visits at most two compact exact candidates in fixed/mixed order;
// only one intermediate is alive at a time. No frame or archive state.
using LexicalCandidateConsumer = std::function<void(LexicalMode, std::span<const std::byte>)>;
void visit_lexical_candidates(std::string_view values, std::size_t count, bool include_mixed,
                              const LexicalCandidateConsumer& consume);

// Purpose: Restore lexical strings with exactly the original spelling.
// Inputs: Just-created intermediate, exact value count, literal byte size
// and its recorded fixed/mixed scale mode.
// Outputs: Original newline-separated strings; throws on inconsistent extent.
[[nodiscard]] std::string restore_lexical_column(std::span<const std::byte> payload, std::size_t count,
                                                 std::size_t literal_size, LexicalMode mode = LexicalMode::FixedScale);

}  // namespace flitzzip::structured
