#include "unix_compress/unix_compress_adapter.hpp"

#include "core/archive_stream_progress.hpp"
#include "core/file_manifest.hpp"
#include "core/file_publish.hpp"
#include "core/path_safety.hpp"
#include "core/stream_archive_path.hpp"
#include "core/path_text.hpp"
#include "core/resource_limit_checks.hpp"
#include "core/result.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace flitzzip {
namespace {

constexpr std::size_t kIoBufferBytes = 64U * 1024U;
constexpr unsigned char kMagic0 = 0x1FU;
constexpr unsigned char kMagic1 = 0x9DU;
constexpr unsigned char kBlockModeFlag = 0x80U;
constexpr unsigned char kReservedFlags = 0x60U;
constexpr unsigned char kMaxBitsMask = 0x1FU;
constexpr int kInitialBits = 9;
constexpr int kMaxBits = 16;
constexpr std::uint32_t kClearCode = 256U;
constexpr std::uint32_t kFirstBlockCode = 257U;
constexpr std::uint32_t kFirstNonBlockCode = 256U;
constexpr std::uint32_t kMaxDictionaryEntries = 1U << kMaxBits;
constexpr std::uint64_t kHeaderBits = 3U * 8U;

// Candidate selection handles only malformed code streams. I/O and observer failures keep their original error.
class UnixCompressDataError final : public ArchiveError {
  public:
    using ArchiveError::ArchiveError;
};

// Purpose: Write all bytes in a buffer to a binary stream.
// Inputs: `output` is the destination stream and `bytes` is the payload to append.
// Outputs: Appends bytes or throws on stream failure.
void write_exact(std::ofstream& output, std::span<const unsigned char> bytes) {
    if (bytes.empty()) {
        return;
    }
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!output) {
        throw ArchiveError("failed to write Unix Compress stream");
    }
}

// Purpose: Return the highest code representable by an LZW width.
// Inputs: `bits` is the active code width.
// Outputs: Returns `(1 << bits) - 1`, or throws for invalid widths.
std::uint32_t max_code_for_width(int bits) {
    if (bits < kInitialBits || bits > kMaxBits) {
        throw ArchiveError("invalid Unix Compress code width");
    }
    return (1U << static_cast<unsigned int>(bits)) - 1U;
}

// Purpose: Return the Unix Compress encoder threshold for increasing code width.
// Inputs: `bits` is the active code width.
// Outputs: Returns the reference `extcode` threshold used before reading the next byte.
std::uint32_t compressor_extcode_for_width(int bits) {
    if (bits < kInitialBits || bits > kMaxBits) {
        throw ArchiveError("invalid Unix Compress compressor code width");
    }
    const auto base = 1U << static_cast<unsigned int>(bits);
    return bits < kMaxBits ? base + 1U : base;
}

// Purpose: Return the Unix Compress decoder threshold for increasing code width.
// Inputs: `bits` is the active width and `max_bits` is the stream-declared dictionary width.
// Outputs: Returns the reference `maxcode` value used before reading each code.
std::uint32_t decoder_max_code_for_width(int bits, int max_bits) {
    if (bits < kInitialBits || bits > max_bits || max_bits > kMaxBits) {
        throw ArchiveError("invalid Unix Compress decoder code width");
    }
    if (bits == max_bits) {
        return 1U << static_cast<unsigned int>(max_bits);
    }
    return max_code_for_width(bits);
}

// Purpose: Build a compact dictionary key from a prefix code and next byte.
// Inputs: `prefix` is an existing LZW code and `suffix` is the next byte.
// Outputs: Returns a stable 24-bit key for the compressor dictionary.
std::uint32_t dictionary_key(std::uint32_t prefix, unsigned char suffix) {
    return (prefix << 8U) | static_cast<std::uint32_t>(suffix);
}

// Purpose: Convert compressed payload bytes to bits while detecting overflow.
// Inputs: `payload_bytes` is the bounded compressed byte count after the `.Z` header.
// Outputs: Returns bit count or throws before unsigned wraparound.
std::uint64_t payload_bits_from_bytes(std::uint64_t payload_bytes) {
    if (payload_bytes > (std::numeric_limits<std::uint64_t>::max() - kHeaderBits) / 8ULL) {
        throw ArchiveError("Unix Compress payload bit count overflows");
    }
    return payload_bytes * 8ULL;
}

// Unix Compress aligns each group of eight old-width codes relative to its segment's starting bit.
constexpr std::uint64_t unix_compress_group_padding(std::uint64_t segment_bits, int width) noexcept {
    const auto group_bits = static_cast<std::uint64_t>(width) * 8U;
    const auto used = segment_bits % group_bits;
    return used == 0U ? 0U : group_bits - used;
}

class UnixCompressCodeWriter {
  public:
    // Purpose: Create a continuous `.Z` code writer over an output stream.
    // Inputs: `output` is the destination stream.
    // Outputs: Initializes a 9-bit writer.
    explicit UnixCompressCodeWriter(std::ofstream& output) : output_(output) {}

    // Purpose: Change the active LZW code width at the reference `.Z` alignment boundary.
    // Inputs: `bits` is the new width.
    // Outputs: Pads to the next old-width code group and uses `bits` for later codes.
    void set_width(int bits) {
        if (bits == width_) {
            return;
        }
        align_to_width_boundary();
        width_ = bits;
    }

    // Purpose: Write one LZW code using the current `.Z` bit packing.
    // Inputs: `code` is the dictionary code to encode.
    // Outputs: Appends bits least-significant first, or throws on invalid codes/write failure.
    void write_code(std::uint32_t code) {
        if (code > max_code_for_width(width_)) {
            throw ArchiveError("Unix Compress code exceeds active width");
        }
        for (int bit = 0; bit < width_; ++bit) {
            write_bit((code & (1U << static_cast<unsigned int>(bit))) != 0U);
        }
    }

    // Purpose: Finish the final partial `.Z` byte.
    // Inputs: None.
    // Outputs: Writes any final partial byte and returns the encoded size including the three-byte header.
    std::uint64_t finish() {
        flush_partial_byte();
        return logical_bits_ / 8U + (logical_bits_ % 8U != 0U ? 1U : 0U);
    }

  private:
    // Purpose: Append one packed bit to the output stream.
    // Inputs: `set` is true when the bit value is one.
    // Outputs: Writes completed bytes immediately.
    void write_bit(bool set) {
        if (set) {
            current_byte_ |= static_cast<unsigned char>(1U << static_cast<unsigned int>(bits_in_byte_));
        }
        ++bits_in_byte_;
        ++logical_bits_;
        if (bits_in_byte_ == 8) {
            const std::array<unsigned char, 1> byte{current_byte_};
            write_exact(output_, byte);
            current_byte_ = 0;
            bits_in_byte_ = 0;
        }
    }

    // Purpose: Pad output to the next old-width `.Z` code group boundary.
    // Inputs: None; uses the current width before it changes.
    // Outputs: Pads from the previous width change, or from the payload start for the first group.
    void align_to_width_boundary() {
        const auto padding = unix_compress_group_padding(logical_bits_ - group_origin_, width_);
        for (std::uint64_t index = 0; index < padding; ++index) {
            write_bit(false);
        }
        group_origin_ = logical_bits_;
    }

    // Purpose: Flush the final partially filled byte.
    // Inputs: None.
    // Outputs: Writes one byte only when it contains pending bits.
    void flush_partial_byte() {
        if (bits_in_byte_ == 0) {
            return;
        }
        const std::array<unsigned char, 1> byte{current_byte_};
        write_exact(output_, byte);
        current_byte_ = 0;
        bits_in_byte_ = 0;
    }

    std::ofstream& output_;
    std::uint64_t logical_bits_ = kHeaderBits;
    std::uint64_t group_origin_ = kHeaderBits;
    unsigned char current_byte_ = 0;
    int width_ = kInitialBits;
    int bits_in_byte_ = 0;
};

class UnixCompressCodeReader {
  public:
    // Purpose: Create a continuous `.Z` code reader over a bounded compressed payload.
    // Inputs: `input` is positioned at the payload and `payload_bytes` is the available byte count.
    // The historical writer's alignment used the absolute file offset, including the header.
    UnixCompressCodeReader(std::ifstream& input, std::uint64_t payload_bytes, UnixCompressAlignment alignment)
        : input_(input), payload_limit_bits_(kHeaderBits + payload_bits_from_bytes(payload_bytes)),
          legacy_(alignment == UnixCompressAlignment::FlitzZipLegacy), group_origin_(legacy_ ? 0U : kHeaderBits) {}

    [[nodiscard]] bool legacy() const noexcept {
        return legacy_;
    }

    // The historical encoder could end with one literal in the old width when EOF coincided with dictionary growth.
    [[nodiscard]] bool has_legacy_terminal_code() const noexcept {
        const auto remaining = payload_limit_bits_ - logical_bits_;
        const auto width = static_cast<std::uint64_t>(width_);
        const auto padding = unix_compress_group_padding(logical_bits_, width_);
        return legacy_ && remaining >= width && remaining < width + 8U && remaining < padding + width + 1U;
    }

    // Purpose: Change the active LZW code width at the reference `.Z` alignment boundary.
    // Inputs: `bits` is the new width.
    // Outputs: Discards old-width padding bits and uses `bits` for later codes.
    void set_width(int bits) {
        if (bits == width_) {
            return;
        }
        align_to_width_boundary();
        width_ = bits;
    }

    // Purpose: Reset width after a CLEAR code while still consuming reference padding.
    // Inputs: `bits` is the reset width, normally 9.
    // Outputs: Discards old-width padding and then switches to `bits`.
    void reset_width(int bits) {
        align_to_width_boundary();
        width_ = bits;
    }

    // Purpose: Return how many compressed payload bytes have been read from the host stream.
    // Inputs: None.
    // Outputs: Returns the payload byte counter for progress reporting.
    [[nodiscard]] std::uint64_t consumed_bytes() const {
        return consumed_bytes_;
    }

    // Purpose: Read one LZW code from the current grouped `.Z` bit stream.
    // Inputs: None.
    // Outputs: Returns a code, empty at clean EOF, or throws on stream truncation.
    std::optional<std::uint32_t> read_code() {
        if (payload_limit_bits_ - logical_bits_ < static_cast<std::uint64_t>(width_)) {
            consume_terminal_padding();
            return std::nullopt;
        }

        std::uint32_t code = 0;
        for (int bit = 0; bit < width_; ++bit) {
            if (read_bit()) {
                code |= 1U << static_cast<unsigned int>(bit);
            }
        }
        return code;
    }

  private:
    // Read the physical tail in both layouts. Only historical packing requires zero padding.
    void consume_terminal_padding() {
        if (legacy_ && payload_limit_bits_ - logical_bits_ >= 8U) {
            throw UnixCompressDataError("incomplete terminal code in legacy Unix Compress stream");
        }
        while (logical_bits_ < payload_limit_bits_) {
            if (read_bit() && legacy_) {
                throw UnixCompressDataError("nonzero terminal padding in legacy Unix Compress stream");
            }
        }
    }

    // Purpose: Read one packed bit from the stream.
    // Inputs: None.
    // Outputs: Returns the bit value and advances the absolute bit position.
    bool read_bit() {
        if (logical_bits_ >= payload_limit_bits_) {
            throw ArchiveError("Unix Compress payload is truncated");
        }
        if (bits_in_byte_ == 8) {
            char byte = 0;
            input_.read(&byte, 1);
            if (input_.gcount() != 1) {
                throw ArchiveError("Unix Compress payload is truncated");
            }
            current_byte_ = static_cast<unsigned char>(byte);
            bits_in_byte_ = 0;
            ++consumed_bytes_;
        }
        const bool set =
            (current_byte_ & static_cast<unsigned char>(1U << static_cast<unsigned int>(bits_in_byte_))) != 0U;
        ++bits_in_byte_;
        ++logical_bits_;
        return set;
    }

    // Purpose: Discard bits up to the next old-width `.Z` code group boundary.
    // Inputs: None; uses the current width before it changes.
    // Outputs: Advances through padding bits without returning them as codes.
    void align_to_width_boundary() {
        const auto padding = unix_compress_group_padding(logical_bits_ - group_origin_, width_);
        const auto available = std::min(padding, payload_limit_bits_ - logical_bits_);
        if (legacy_ && available < padding && available >= 8U) {
            throw UnixCompressDataError("incomplete aligned group in legacy Unix Compress stream");
        }
        for (std::uint64_t index = 0; index < available; ++index) {
            if (read_bit() && legacy_) {
                throw UnixCompressDataError("nonzero group padding in legacy Unix Compress stream");
            }
        }
        if (!legacy_) {
            group_origin_ = logical_bits_;
        }
    }

    std::ifstream& input_;
    std::uint64_t payload_limit_bits_ = 0;
    bool legacy_ = false;
    std::uint64_t group_origin_ = 0;
    std::uint64_t consumed_bytes_ = 0;
    std::uint64_t logical_bits_ = kHeaderBits;
    unsigned char current_byte_ = 0;
    int width_ = kInitialBits;
    int bits_in_byte_ = 8;
};

// Purpose: Expand one LZW code into a byte sequence.
// Inputs: `code` is the requested code, `next_code` bounds valid dictionary entries, and `prefix`/`suffix` store the
// dictionary.
// Outputs: Reuses the caller's sequence storage and writes decoded bytes in forward order. Malformed references throw.
void expand_code(std::uint32_t code, std::uint32_t next_code, std::span<const std::uint32_t> prefix,
                 std::span<const unsigned char> suffix, std::vector<unsigned char>& sequence) {
    sequence.clear();
    auto current = code;
    for (std::size_t depth = 0; depth < prefix.size(); ++depth) {
        if (current < 256U) {
            sequence.push_back(static_cast<unsigned char>(current));
            std::reverse(sequence.begin(), sequence.end());
            return;
        }
        if (current >= next_code) {
            throw UnixCompressDataError("Unix Compress stream references an undefined code");
        }
        sequence.push_back(suffix[current]);
        current = prefix[current];
    }
    throw UnixCompressDataError("Unix Compress dictionary chain is too deep");
}

// Purpose: Append decoded bytes to the verified temporary output file.
// Validation uses the same extent accounting without opening a destination file.
void write_output_sequence(std::ofstream* output, std::span<const unsigned char> bytes, std::uint64_t& output_size) {
    output_size = checked_add_extracted_output_bytes(output_size, static_cast<std::uint64_t>(bytes.size()),
                                                     "Unix Compress output");
    if (output != nullptr) {
        write_exact(*output, bytes);
    }
}

struct UnixCompressStreamHeader {
    bool block_mode = false;
    int max_bits = kInitialBits;
    std::uint64_t payload_bytes = 0;
};

struct UnixCompressDecodeState {
    // Purpose: Initialize bounded Unix Compress LZW dictionary state from trusted header values.
    // Inputs: `block_mode` selects CLEAR-code semantics and `max_bits` is the validated stream dictionary width.
    // Outputs: Creates prefix/suffix dictionaries and decoder counters for the payload stream.
    UnixCompressDecodeState(bool block_mode, int max_bits)
        : prefix(static_cast<std::size_t>(decoder_max_code_for_width(max_bits, max_bits))), suffix(prefix.size()),
          dictionary_limit(static_cast<std::uint32_t>(prefix.size())),
          next_code(block_mode ? kFirstBlockCode : kFirstNonBlockCode),
          max_code(decoder_max_code_for_width(code_width, max_bits)) {}

    std::vector<std::uint32_t> prefix;
    std::vector<unsigned char> suffix;
    std::uint32_t dictionary_limit = 0;
    std::uint32_t next_code = 0;
    int code_width = kInitialBits;
    std::uint32_t max_code = 0;
    std::uint32_t old_code = 0;
    unsigned char first_char = 0;
};

// Purpose: Read and validate the three-byte Unix Compress stream header.
// Inputs: `input` is positioned at the start of `archive_path`; `archive_size` bounds payload byte accounting.
// Outputs: Returns validated block mode, maxbits, and payload size; throws on unsupported or malformed headers.
UnixCompressStreamHeader read_unix_compress_header(std::ifstream& input, const std::filesystem::path& archive_path,
                                                   std::uint64_t archive_size) {
    if (!input) {
        throw ArchiveError("cannot open Unix Compress archive: " + path_diagnostic_utf8(archive_path));
    }
    if (archive_size < 3U) {
        throw ArchiveError("Unix Compress stream is too small");
    }
    std::array<unsigned char, 3> header{};
    input.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
    if (!input) {
        throw ArchiveError("failed to read Unix Compress header");
    }
    if (header[0] != kMagic0 || header[1] != kMagic1) {
        throw ArchiveError("invalid Unix Compress header");
    }
    if ((header[2] & kReservedFlags) != 0U) {
        throw ArchiveError("Unix Compress header uses reserved flags");
    }
    const int max_bits = static_cast<int>(header[2] & kMaxBitsMask);
    if (max_bits < kInitialBits || max_bits > kMaxBits) {
        throw ArchiveError("Unix Compress header has unsupported maxbits");
    }
    return UnixCompressStreamHeader{
        .block_mode = (header[2] & kBlockModeFlag) != 0U,
        .max_bits = max_bits,
        .payload_bytes = archive_size - 3U,
    };
}

// Extraction counts compressed input. Layout validation reports zero counters between bounded input or output windows.
struct UnixCompressReadProgress {
    ProgressState* extraction = nullptr;
    const ProgressCallback* observer = nullptr;
    const ProgressCheckpoint* validation = nullptr;
    std::uint64_t reported_input = 0;
    std::uint64_t validated_output = 0;
};

// Report source consumption or invoke the borrowed validation checkpoint. Callback exceptions propagate unchanged.
std::optional<std::uint32_t> read_unix_compress_code_with_progress(UnixCompressCodeReader& reader,
                                                                   UnixCompressReadProgress& progress,
                                                                   std::uint64_t decoded) {
    const auto code = reader.read_code();
    const auto consumed = reader.consumed_bytes();
    if (progress.extraction != nullptr && consumed > progress.reported_input) {
        progress.extraction->add_bytes(consumed - progress.reported_input);
        progress.reported_input = consumed;
        publish_progress(*progress.extraction, *progress.observer);
    } else if (progress.validation != nullptr && (consumed - progress.reported_input >= kIoBufferBytes ||
                                                  decoded - progress.validated_output >= kIoBufferBytes)) {
        progress.reported_input = consumed;
        progress.validated_output = decoded;
        invoke_archive_checkpoint(*progress.validation);
    }
    return code;
}

// Purpose: Write the first literal code in a Unix Compress payload.
// Inputs: `first_code` is the initial code; `output` and `output_size` receive the decoded byte.
// Outputs: Initializes `state` or throws when the stream starts with an invalid dictionary code.
void initialize_unix_compress_decoder_state(UnixCompressDecodeState& state, std::uint32_t first_code,
                                            std::ofstream* output, std::uint64_t& output_size) {
    if (first_code > 255U) {
        throw UnixCompressDataError("Unix Compress stream starts with a non-literal code");
    }
    const unsigned char first_byte = static_cast<unsigned char>(first_code);
    const std::array<unsigned char, 1> first_sequence{first_byte};
    write_output_sequence(output, first_sequence, output_size);
    state.old_code = first_code;
    state.first_char = first_byte;
}

// Purpose: Decode the literal code that follows a Unix Compress CLEAR marker.
// Inputs: `reader` is positioned after CLEAR and `max_bits` is the validated stream dictionary width.
// Outputs: Returns false on clean EOF after CLEAR, otherwise writes one literal and resets `state`.
bool decode_unix_compress_clear_literal(UnixCompressCodeReader& reader, UnixCompressDecodeState& state, int max_bits,
                                        std::ofstream* output, std::uint64_t& output_size,
                                        UnixCompressReadProgress& progress) {
    reader.reset_width(kInitialBits);
    // The post-CLEAR literal is handled here. It consumes the reference decoder's reserved slot before normal codes.
    state.next_code = kFirstBlockCode;
    state.code_width = kInitialBits;
    state.max_code = decoder_max_code_for_width(state.code_width, max_bits);
    const auto maybe_code = read_unix_compress_code_with_progress(reader, progress, output_size);
    if (!maybe_code.has_value()) {
        return false;
    }
    if (*maybe_code > 255U) {
        throw UnixCompressDataError("Unix Compress stream has invalid code after CLEAR");
    }
    const unsigned char literal = static_cast<unsigned char>(*maybe_code);
    const std::array<unsigned char, 1> literal_sequence{literal};
    write_output_sequence(output, literal_sequence, output_size);
    state.old_code = *maybe_code;
    state.first_char = literal;
    return true;
}

// Purpose: Expand one non-CLEAR Unix Compress code through the bounded LZW dictionary.
// Inputs: `code` is the current code and `state` carries the previous-code context.
// Outputs: Overwrites the reusable sequence or throws on malformed future-code references.
void decode_unix_compress_sequence(std::uint32_t code, const UnixCompressDecodeState& state,
                                   std::vector<unsigned char>& sequence) {
    if (code > state.next_code) {
        throw UnixCompressDataError("Unix Compress stream references future code " + std::to_string(code) +
                                    " with next code " + std::to_string(state.next_code) + " at width " +
                                    std::to_string(state.code_width));
    }
    const bool next_code = code == state.next_code;
    expand_code(next_code ? state.old_code : code, state.next_code, state.prefix, state.suffix, sequence);
    if (next_code) {
        sequence.push_back(state.first_char);
    }
}

// Purpose: Advance Unix Compress dictionary and code-width state after writing one decoded sequence.
// Inputs: `code`, `sequence`, and `max_bits` describe the current decoded LZW step.
// Outputs: Mutates `state` and reader alignment exactly as the `.Z` format requires.
void advance_unix_compress_dictionary(UnixCompressCodeReader& reader, UnixCompressDecodeState& state,
                                      std::uint32_t code, std::span<const unsigned char> sequence, int max_bits) {
    if (sequence.empty()) {
        throw ArchiveError("Unix Compress decoded an empty sequence");
    }
    state.first_char = sequence.front();
    if (state.next_code < state.dictionary_limit) {
        state.prefix[state.next_code] = state.old_code;
        state.suffix[state.next_code] = state.first_char;
        ++state.next_code;
    }
    state.old_code = code;
    while (state.next_code > state.max_code && state.code_width < max_bits) {
        if (reader.has_legacy_terminal_code()) {
            break;
        }
        reader.set_width(state.code_width + 1);
        ++state.code_width;
        state.max_code = decoder_max_code_for_width(state.code_width, max_bits);
    }
}

// Decode one payload from its first code using the selected alignment. A null output still validates all codes.
std::uint64_t decode_unix_compress_payload(std::ifstream& input, std::ofstream* output,
                                           const UnixCompressStreamHeader& stream, UnixCompressAlignment alignment,
                                           UnixCompressReadProgress progress) {
    UnixCompressCodeReader reader(input, stream.payload_bytes, alignment);
    UnixCompressDecodeState state(stream.block_mode, stream.max_bits);
    std::uint64_t output_size = 0;
    const auto first_code = read_unix_compress_code_with_progress(reader, progress, output_size);
    if (!first_code.has_value()) {
        return output_size;
    }
    initialize_unix_compress_decoder_state(state, *first_code, output, output_size);

    std::vector<unsigned char> sequence;
    while (true) {
        const auto maybe_code = read_unix_compress_code_with_progress(reader, progress, output_size);
        if (!maybe_code.has_value()) {
            break;
        }
        const auto code = *maybe_code;
        if (stream.block_mode && code == kClearCode) {
            if (reader.legacy()) {
                throw UnixCompressDataError("legacy FlitzZip Unix Compress streams do not contain CLEAR codes");
            }
            if (!decode_unix_compress_clear_literal(reader, state, stream.max_bits, output, output_size, progress)) {
                break;
            }
            continue;
        }
        decode_unix_compress_sequence(code, state, sequence);
        write_output_sequence(output, sequence, output_size);
        advance_unix_compress_dictionary(reader, state, code, sequence, stream.max_bits);
    }
    return output_size;
}

void seek_unix_compress_input(std::ifstream& input, std::streamoff offset) {
    input.clear();
    input.seekg(offset, std::ios::beg);
    if (!input) {
        throw ArchiveError("cannot seek to Unix Compress payload");
    }
}

// Earlier FlitzZip writers emitted block-mode 16-bit streams with a zero-filled gap at the first width increase.
// Before that increase, their code packing agrees with standard Unix Compress.
bool may_use_legacy_alignment(std::ifstream& input, const UnixCompressStreamHeader& stream) {
    constexpr auto first_group_bits = ((1U << kInitialBits) - kFirstBlockCode + 1U) * kInitialBits;
    constexpr auto first_padding_bytes = unix_compress_group_padding(kHeaderBits + first_group_bits, kInitialBits) / 8U;
    constexpr auto first_wide_code_bytes = (kInitialBits + 1U + 7U) / 8U;
    if (!stream.block_mode || stream.max_bits != kMaxBits ||
        stream.payload_bytes < first_group_bits / 8U + first_padding_bytes + first_wide_code_bytes) {
        return false;
    }
    seek_unix_compress_input(input, static_cast<std::streamoff>((kHeaderBits + first_group_bits) / 8U));
    std::array<char, first_padding_bytes> bytes{};
    input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!input) {
        throw ArchiveError("cannot read Unix Compress alignment probe");
    }
    return std::ranges::all_of(bytes, [](char byte) { return byte == '\0'; });
}

bool validates_unix_compress_layout(std::ifstream& input, const UnixCompressStreamHeader& stream,
                                    UnixCompressAlignment alignment, const ProgressCheckpoint& checkpoint) {
    seek_unix_compress_input(input, static_cast<std::streamoff>(kHeaderBits / 8U));
    invoke_archive_checkpoint(checkpoint);
    try {
        (void)decode_unix_compress_payload(input, nullptr, stream, alignment, {.validation = &checkpoint});
    } catch (const UnixCompressDataError&) {
        return false;
    }
    return true;
}

// Resolve a possible historical stream before any destination changes. A decoder error that disproves one layout
// permits the other. When both layouts validate, explicit user selection is required to avoid silent byte changes.
UnixCompressAlignment select_unix_compress_alignment(std::ifstream& input, const UnixCompressStreamHeader& stream,
                                                     UnixCompressAlignment requested,
                                                     const ProgressCheckpoint& checkpoint) {
    if (requested == UnixCompressAlignment::FlitzZipLegacy) {
        if (!stream.block_mode || stream.max_bits != kMaxBits) {
            throw ArchiveError("legacy FlitzZip Unix Compress requires a block-mode 16-bit stream");
        }
        return requested;
    }
    if (requested == UnixCompressAlignment::Standard || !may_use_legacy_alignment(input, stream)) {
        return UnixCompressAlignment::Standard;
    }
    if (!validates_unix_compress_layout(input, stream, UnixCompressAlignment::FlitzZipLegacy, checkpoint)) {
        invoke_archive_checkpoint(checkpoint);
        return UnixCompressAlignment::Standard;
    }
    if (validates_unix_compress_layout(input, stream, UnixCompressAlignment::Standard, checkpoint)) {
        throw ArchiveError(
            "ambiguous Unix Compress alignment. Use --z-alignment standard or --z-alignment flitzzip-legacy");
    }
    invoke_archive_checkpoint(checkpoint);
    return UnixCompressAlignment::FlitzZipLegacy;
}

// Hold the source identity through all layout probes and the final decode. Rewind the
// same stream after selection so readback and extraction start at the first packed code.
struct UnixCompressInput {
    UnixCompressInput(const std::filesystem::path& path, UnixCompressAlignment requested,
                      const ProgressCheckpoint& checkpoint)
        : source(pin_source_file(path)), bytes(source.path(), std::ios::binary),
          header(read_unix_compress_header(bytes, path, source.size())),
          alignment(select_unix_compress_alignment(bytes, header, requested, checkpoint)) {
        seek_unix_compress_input(bytes, static_cast<std::streamoff>(kHeaderBits / 8U));
    }

    PinnedSourceFile source;
    std::ifstream bytes;
    UnixCompressStreamHeader header;
    UnixCompressAlignment alignment;
};

struct UnixCompressEncodeState {
    // Purpose: Initialize bounded Unix Compress encoder dictionary state.
    // Inputs: None; FlitzZip emits block-mode 16-bit `.Z` streams.
    // Outputs: Creates the compressor dictionary and counters for a new payload.
    UnixCompressEncodeState() {
        dictionary.reserve(kMaxDictionaryEntries);
    }

    std::unordered_map<std::uint32_t, std::uint32_t> dictionary;
    std::uint32_t next_code = kFirstBlockCode;
    int code_width = kInitialBits;
    std::uint32_t extcode = compressor_extcode_for_width(code_width);
    bool have_current = false;
    std::uint32_t current_code = 0;
};

// Purpose: Advance the Unix Compress encoder width at the reference packed boundary.
// Inputs: `writer` owns output bit packing and `state` carries dictionary counters.
// Outputs: Mutates the active writer width and threshold when the dictionary requires it.
void advance_unix_compress_encoder_width(UnixCompressCodeWriter& writer, UnixCompressEncodeState& state) {
    if (state.next_code < state.extcode || state.current_code >= kFirstBlockCode) {
        return;
    }
    if (state.code_width < kMaxBits) {
        writer.set_width(state.code_width + 1);
        ++state.code_width;
        state.extcode = compressor_extcode_for_width(state.code_width);
        return;
    }
    state.extcode = kMaxDictionaryEntries + static_cast<std::uint32_t>(kIoBufferBytes);
}

// Purpose: Encode one source byte into the Unix Compress LZW stream.
// Inputs: `value` is the next uncompressed byte; `writer` and `state` carry encoder state.
// Outputs: Writes completed codes as needed and extends the dictionary until the format limit.
void encode_unix_compress_byte(UnixCompressCodeWriter& writer, UnixCompressEncodeState& state, unsigned char value) {
    if (!state.have_current) {
        state.current_code = value;
        state.have_current = true;
        return;
    }
    advance_unix_compress_encoder_width(writer, state);
    const auto key = dictionary_key(state.current_code, value);
    const auto found = state.dictionary.find(key);
    if (found != state.dictionary.end()) {
        state.current_code = found->second;
        return;
    }

    writer.write_code(state.current_code);
    if (state.next_code < kMaxDictionaryEntries) {
        state.dictionary.emplace(key, state.next_code);
        ++state.next_code;
    }
    state.current_code = value;
}

// Purpose: Encode a buffered byte range into a Unix Compress payload.
// Inputs: `bytes` is a contiguous chunk read from the source file.
// Outputs: Appends any complete LZW codes and mutates `state` for subsequent chunks.
void encode_unix_compress_buffer(UnixCompressCodeWriter& writer, UnixCompressEncodeState& state,
                                 std::span<const unsigned char> bytes) {
    for (const auto value : bytes) {
        encode_unix_compress_byte(writer, state, value);
    }
}

// Purpose: Write a complete Unix Compress payload from an input stream to an output stream.
// Inputs: `input` is the opened source, `output` is a temporary archive, and progress is active.
// Outputs: Returns the complete encoded byte count, updates progress, and throws on read/write failures.
std::uint64_t encode_unix_compress_payload(std::ifstream& input, std::ofstream& output, ProgressState& progress,
                                           const ProgressCallback& progress_callback,
                                           const std::filesystem::path& source_file) {
    const std::array<unsigned char, 3> header{kMagic0, kMagic1, static_cast<unsigned char>(kBlockModeFlag | kMaxBits)};
    write_exact(output, header);

    UnixCompressCodeWriter writer(output);
    UnixCompressEncodeState state;
    std::array<unsigned char, kIoBufferBytes> buffer{};
    for (;;) {
        input.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        const auto bytes_read = static_cast<std::size_t>(input.gcount());
        encode_unix_compress_buffer(writer, state, std::span<const unsigned char>(buffer.data(), bytes_read));
        if (bytes_read > 0U) {
            progress.add_bytes(bytes_read);
            publish_progress(progress, progress_callback);
        }
        if (input.bad() || (input.fail() && !input.eof())) {
            throw ArchiveError("failed to read Unix Compress source file: " + path_diagnostic_utf8(source_file));
        }
        if (input.eof()) {
            break;
        }
    }

    if (state.have_current) {
        advance_unix_compress_encoder_width(writer, state);
        writer.write_code(state.current_code);
    }
    return writer.finish();
}

struct UnixCompressWriteLengths {
    std::uint64_t encoded;
    std::uint64_t decoded;
};

// Read an entire pinned stream in the requested layout. A checked writer supplies both lengths, which
// the format itself does not store. Only announce a completed entry after both agree.
OperationStats verify_unix_compress_stream(const std::filesystem::path& archive_path, UnixCompressAlignment alignment,
                                           const ProgressCallback& observer,
                                           std::optional<UnixCompressWriteLengths> written = {}) {
    const auto started = std::chrono::steady_clock::now();
    const auto checkpoint = make_archive_verification_checkpoint(observer);
    UnixCompressInput input(archive_path, alignment, checkpoint);
    invoke_archive_checkpoint(checkpoint);
    const auto decoded =
        decode_unix_compress_payload(input.bytes, nullptr, input.header, input.alignment, {.validation = &checkpoint});
    if (written && (input.source.size() != written->encoded || decoded != written->decoded)) {
        throw ArchiveError("written Unix Compress stream readback size mismatch");
    }
    publish_archive_verification_complete(observer, decoded, 1);
    OperationStats stats;
    stats.input_bytes = input.source.size();
    stats.output_bytes = decoded;
    stats.entries = 1;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace

// Create one standard Unix Compress stream, preserving the writer's existing synchronous close checkpoint.
OperationStats create_unix_compress_archive(const std::vector<std::filesystem::path>& sources,
                                            const std::filesystem::path& output_archive, const CompressOptions& options,
                                            const ProgressCallback& progress_callback) {
    if (sources.size() != 1U) {
        throw ArchiveError("Unix Compress compatibility requires exactly one regular-file source");
    }
    const auto& source_file = sources.front();
    const auto started = std::chrono::steady_clock::now();
    if (!std::filesystem::is_regular_file(source_file)) {
        throw ArchiveError("Unix Compress requires one regular file: " + path_diagnostic_utf8(source_file));
    }
    std::error_code equivalent_error;
    if (std::filesystem::exists(output_archive) &&
        std::filesystem::equivalent(source_file, output_archive, equivalent_error) && !equivalent_error) {
        throw SecurityError("refusing to overwrite the Unix Compress source file: " +
                            path_diagnostic_utf8(output_archive));
    }

    const auto source = pin_source_file(source_file);
    const auto input_size = source.size();
    ProgressState progress;
    progress.start(OperationKind::Compress, input_size, 1);
    progress.set_current(path_diagnostic_utf8(source_file.filename()));
    publish_progress(progress, progress_callback);

    std::ifstream input(source.path(), std::ios::binary);
    if (!input) {
        throw ArchiveError("cannot open Unix Compress source file: " + path_diagnostic_utf8(source_file));
    }
    FilePublishTransaction publication(output_archive);
    std::ofstream output(publication.staging_path(), std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create Unix Compress archive: " + path_diagnostic_utf8(output_archive));
    }
    const auto encoded = encode_unix_compress_payload(input, output, progress, progress_callback, source_file);
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize Unix Compress archive: " + path_diagnostic_utf8(output_archive));
    }
    publish_progress(progress, progress_callback);
    if (options.verify_after_write) {
        // This encoder always emits standard group alignment. Recovery probing is for archives of unknown origin.
        (void)verify_unix_compress_stream(publication.staging_path(), UnixCompressAlignment::Standard,
                                          progress_callback, UnixCompressWriteLengths{encoded, input_size});
    }
    publication.commit(true);
    progress.finish_entry();
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = input_size;
    stats.output_bytes = encoded;
    stats.entries = 1;
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

// Preserve the single-file writer's ordinary output and callback contract.
OperationStats compress_unix_compress_file(const std::filesystem::path& source_file,
                                           const std::filesystem::path& output_archive,
                                           const ProgressCallback& progress_callback) {
    return create_unix_compress_archive({source_file}, output_archive, {}, progress_callback);
}

// Purpose: Compress the supported Unix Compress source set.
// Inputs: `sources` must contain exactly one regular-file path, `output_archive` is the target, and progress is
// optional.
// Outputs: Delegates to the single-file writer and returns operation statistics.
OperationStats compress_unix_compress(const std::vector<std::filesystem::path>& sources,
                                      const std::filesystem::path& output_archive,
                                      const ProgressCallback& progress_callback) {
    return create_unix_compress_archive(sources, output_archive, {}, progress_callback);
}

OperationStats verify_unix_compress(const std::filesystem::path& archive_path, UnixCompressAlignment alignment,
                                    const ProgressCallback& observer) {
    return verify_unix_compress_stream(archive_path, alignment, observer);
}

OperationStats extract_unix_compress_file(const std::filesystem::path& archive_path,
                                          const std::filesystem::path& destination, bool overwrite,
                                          const ProgressCallback& progress_callback) {
    return extract_unix_compress_with_alignment(archive_path, destination, overwrite, UnixCompressAlignment::Automatic,
                                                progress_callback);
}

OperationStats extract_unix_compress_with_alignment(const std::filesystem::path& archive_path,
                                                    const std::filesystem::path& destination, bool overwrite,
                                                    UnixCompressAlignment alignment,
                                                    const ProgressCallback& progress_callback) {
    const auto started = std::chrono::steady_clock::now();
    const auto checkpoint = make_borrowed_archive_validation_checkpoint(std::cref(progress_callback));
    UnixCompressInput input(archive_path, alignment, checkpoint);

    // `.Z` streams have no embedded trusted filename; derive one safe member
    // name from the host archive path and validate it through the shared join.
    const auto entry_name = single_stream_entry_name(archive_path, {{".z", ""}});
    validate_single_stream_materialization_name(entry_name);
    create_verified_directories(destination);
    const auto target = safe_join_archive_path(destination, entry_name, ArchivePathEncoding::Utf8);
    if (!overwrite && std::filesystem::exists(target)) {
        throw SecurityError("refusing to overwrite existing Unix Compress extraction target: " +
                            path_diagnostic_utf8(target));
    }

    FilePublishTransaction publication(target);
    std::ofstream output(publication.staging_path(), std::ios::binary | std::ios::trunc);
    if (!output) {
        throw ArchiveError("cannot create Unix Compress extraction target: " + path_diagnostic_utf8(target));
    }

    ProgressState progress;
    progress.start(OperationKind::Extract, input.header.payload_bytes, 1);
    progress.set_current(entry_name);
    publish_progress(progress, progress_callback);

    const auto output_size = decode_unix_compress_payload(input.bytes, &output, input.header, input.alignment,
                                                          {.extraction = &progress, .observer = &progress_callback});
    output.close();
    if (!output) {
        throw ArchiveError("failed to finalize Unix Compress extraction target: " + path_diagnostic_utf8(target));
    }
    publish_progress(progress, progress_callback);
    publication.commit(overwrite);
    progress.finish_entry();
    publish_progress(progress, progress_callback);

    OperationStats stats;
    stats.input_bytes = input.source.size();
    stats.output_bytes = output_size;
    stats.entries = 1;
    stats.gpu_used = false;
    stats.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return stats;
}

}  // namespace flitzzip
