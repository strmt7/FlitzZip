// Public-only consumer: compiled without the explicit private donor profile.
#include "block_codec_v1.hpp"

#include <type_traits>

bool block_codec_public_consumer() {
    namespace v = flitz::codec::v1;
    static_assert(v::maximum == 65536U && v::fixed == 64U && v::maximum_wire == 65600U);
    static_assert(std::is_trivially_copyable_v<v::Meta> && std::is_trivially_copyable_v<v::Work> &&
                  std::is_trivially_copyable_v<v::EncodeResult>);
    return v::inspect({}).status == v::Status::extent && v::Meta{} == v::Meta{} && v::Work{} == v::Work{};
}
