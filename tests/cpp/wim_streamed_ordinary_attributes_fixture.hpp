#pragma once

// Original shared native ordinary-attribute fixture. The previously checked
// literal body, ordered edits and every independent digest remain exact.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace flitz::research::wim_streamed_ordinary_attributes_fixture {
inline constexpr std::size_t kWire = 1758U, kMetadataAt = 224U, kMetadataSize = 632U, kDigestAt = 886U;
inline constexpr std::string_view kBaseHex = "4d5357494d000000d0000000000d010080000000000000005100000000000000"
                                             "0000000000000000010001000100000064000000000000025803000000000000"
                                             "64000000000000002203000000000002bc030000000000002203000000000000"
                                             "0000000000000000000000000000000000000000000000000000000000000000"
                                             "0000000000000000000000000000000000000000000000000000000000000000"
                                             "0000000000000000000000000000000000000000000000000000000000000000"
                                             "000000000000000000000000000000000102030405060708090a0b0c0d0e0f10"
                                             "0800000000000000680000000000000010000000ffffffff7800000000000000"
                                             "00000000000000000000000000000000000062b73eded601000062b73eded601"
                                             "000062b73eded601000000000000000000000000000000000000000000000000"
                                             "0000000000000000000000000000000000000000000000007000000000000000"
                                             "10000000fffffffff00100000000000000000000000000000000000000000000"
                                             "000062b73eded601000062b73eded601000062b73eded6010000000000000000"
                                             "0000000000000000000000000000000000000000000000000000000008006300"
                                             "61006600e9000000800000000000000020000000ffffffff0000000000000000"
                                             "00000000000000000000000000000000000062b73eded601000062b73eded601"
                                             "000062b73eded601000000000000000000000000000000000000000000000000"
                                             "000000000000000000000000160065006d007000740079002d00e9002e007400"
                                             "7800740000000000800000000000000020000000ffffffff0000000000000000"
                                             "00000000000000000000000000000000000062b73eded601000062b73eded601"
                                             "000062b73eded6012cc429832452134629f1f6d296ec8aefb4e4d8a900000000"
                                             "000000000000000000000000160065006d007000740079002d0062002e007400"
                                             "78007400000000000000000000000000800000000000000020000000ffffffff"
                                             "000000000000000000000000000000000000000000000000000062b73eded601"
                                             "000062b73eded601000062b73eded6012cc429832452134629f1f6d296ec8aef"
                                             "b4e4d8a9000000000000000000000000000000001200e5652c672d003dd880de"
                                             "2e00740078007400000000000000000000000000000000007802000000000002"
                                             "e00000000000000078020000000000000100010000008b2740b1151371b7078e"
                                             "3a295aada00e4d87df151000000000000000d000000000000000100000000000"
                                             "00000100020000002cc429832452134629f1f6d296ec8aefb4e4d8a9fffe3c00"
                                             "570049004d003e003c0049004d00410047004500200049004e00440045005800"
                                             "3d002200310022003e003c004e0041004d0045003e0053007400720065006100"
                                             "6d0065006400200055006e00690063006f006400650020006600690078007400"
                                             "7500720065003c002f004e0041004d0045003e003c0044004900520043004f00"
                                             "55004e0054003e0032003c002f0044004900520043004f0055004e0054003e00"
                                             "3c00460049004c00450043004f0055004e0054003e0033003c002f0046004900"
                                             "4c00450043004f0055004e0054003e003c0054004f00540041004c0042005900"
                                             "5400450053003e00330032003c002f0054004f00540041004c00420059005400"
                                             "450053003e003c0048004100520044004c0049004e004b004200590054004500"
                                             "53003e0030003c002f0048004100520044004c0049004e004b00420059005400"
                                             "450053003e003c004300520045004100540049004f004e00540049004d004500"
                                             "3e003c00480049004700480050004100520054003e0030007800300031004400"
                                             "360044004500330045003c002f00480049004700480050004100520054003e00"
                                             "3c004c004f00570050004100520054003e003000780042003700360032003000"
                                             "3000300030003c002f004c004f00570050004100520054003e003c002f004300"
                                             "520045004100540049004f004e00540049004d0045003e003c004c0041005300"
                                             "54004d004f00440049004600490043004100540049004f004e00540049004d00"
                                             "45003e003c00480049004700480050004100520054003e003000780030003100"
                                             "4400360044004500330045003c002f0048004900470048005000410052005400"
                                             "3e003c004c004f00570050004100520054003e00300078004200370036003200"
                                             "30003000300030003c002f004c004f00570050004100520054003e003c002f00"
                                             "4c004100530054004d004f00440049004600490043004100540049004f004e00"
                                             "540049004d0045003e003c002f0049004d004100470045003e003c0054004f00"
                                             "540041004c00420059005400450053003e003900350036003c002f0054004f00"
                                             "540041004c00420059005400450053003e003c002f00570049004d003e00";

struct Edit {
    std::size_t offset{}, width{};
    std::uint64_t value{};
};
struct Variant {
    std::string_view name;
    std::array<Edit, 3U> edits;
    std::size_t edits_count;
    bool repair_metadata;
    std::string_view reason, old_reason, strong_hex, legacy_hex;
};
inline constexpr std::array<Variant, 31U> kCases{{
    {"baseline", std::array<Edit, 3U>{Edit{}, Edit{}, Edit{}}, 0U, false, "PASS", "PASS",
     "4f4027815f34933c1629dd81946ffca37e8a6164fdcc66c2a9aeb7f560fe7675", "ce4574aa8767b4031c36be3abcb284f8f399fbd8"},
    {"root_hidden", std::array<Edit, 3U>{Edit{240U, 4U, UINT64_C(18)}, Edit{}, Edit{}}, 1U, true, "PASS",
     "raw attributes held", "15f0cfe9c3c448395c93ed69342d53015b0a3ca385ce0e9dcf0012637ca57ef9",
     "9f8cb68f8ff689a530af8a353c6a17bad953006b"},
    {"directory_ordinary", std::array<Edit, 3U>{Edit{352U, 4U, UINT64_C(8246)}, Edit{}, Edit{}}, 1U, true, "PASS",
     "raw attributes held", "559b252b7e520367740a93469b6b41c62602c3c3342deb7870786fa9595879f5",
     "785b47d16f056b24ef92187be6bfd6aba50ca487"},
    {"file_attributes_combined",
     std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(128)}, Edit{464U, 4U, UINT64_C(2)}, Edit{592U, 4U, UINT64_C(33)}}, 3U,
     true, "PASS", "raw attributes held", "4a25cfb990df123a00784cfd07d6395eae488ca64ab1de64fe80609dba53c03b",
     "a326c87e3eb7c1bc0fcdb1e43b3b03bb5e98f5e5"},
    {"invalid_attr_0", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(0)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "87e1025e74ff3234d65f320856449a7588a3fdbc1b1440911bb1ac77834a77c9",
     "e60013e8ac6c8c98decaa64c445da8ae100b774c"},
    {"invalid_attr_81", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(129)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "cd7a6443ab6568432a2dba302712557d3b4bc24a450a96b9d0a1a482b4e27cad",
     "2833f9e9e8aa6238758d62241ec5e31750687cdf"},
    {"invalid_attr_100", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(256)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "e20e322f33f9014f478f7c69e4fd6d1596890d3d60de73fc6fc19e694e386436",
     "088e4e60b43371496307c432916c37ed86883556"},
    {"invalid_attr_200", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(512)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "d4a712dfff4682dd525b73ca57bfe81d1b589dfddd8c1dc7f6daca2a18ee800f",
     "0dc2aaa7f2ddc7892f0a6228d3f1618716dffc44"},
    {"invalid_attr_400", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(1024)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "d082491f933dd51e9f4617bd05bf711071baf0bbbfc9ac0184912ddbc05e916f",
     "785774f08ef95afcd4e9fca59587bd191267aeaa"},
    {"invalid_attr_800", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(2048)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "4c88e8181376b269effa4a69de6205b8f7f7f6a0e9e0ea2bf030d453622352bf",
     "5e3efaac9181cf2f159d1d58d1d795af15f16ee2"},
    {"invalid_attr_1000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(4096)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "2681d6fc0b3bbcf0271812a978d2aa89e0a9c45482e5d0ee26d9cf2df2f31792",
     "3d8feec3a55056222ec919b23b9c87d330794096"},
    {"invalid_attr_4000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(16384)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "442a2bc9b9dd9a37eed2919c005f38b497d83c837b13f388baef37829c44f7ff",
     "7ca3ae45c4881e89bf5743838e0ed28f95e94ccf"},
    {"invalid_attr_8000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(32768)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "1c9dff00f981b0a1c4969fefe227e4bcc04867f98f48fad3ef77bdd7badc909a",
     "bc8ee7a9a684570f5babf8fa5078ecec20e73c3e"},
    {"invalid_attr_10000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(65536)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "5118003ea91e280109d5c8d782dfcfba129d44cabe2cf8954a0c440d9869aada",
     "a3b5262928532d969624e07cfa4ed1db1a5aaf15"},
    {"invalid_attr_40000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(262144)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "d7304ea8b74707546fa2fbea505bb90bf470fc77dbad3fefaef0acb80881dc83",
     "731156f89869a0e1b6df9236128db5b2b695dd2b"},
    {"invalid_attr_80000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(524288)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "48e4e8eb1929fe2b55a15ec2a89c53bdf4f1244eba4e223983d4c13402ef88bb",
     "6c69371bd847b28143bcd44f06706d68e5f2b12b"},
    {"invalid_attr_100000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(1048576)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "4b68736e36d7e14b1462c3ce52e586273b84603e1789fef75ecc6f9df41a05d2",
     "3ee1f0c1441d0065704d0e7c011bc8cce2df8cdf"},
    {"invalid_attr_400000", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(4194304)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "55f37c7df38d0159e82e4ca69ae18a25d39e46366cc0cefc183a0f9774470c9b",
     "156117bc176ce9cd42abab35910788ec847c0ef2"},
    {"invalid_attr_ffffffff", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(4294967295)}, Edit{}, Edit{}}, 1U, true,
     "raw ordinary attributes held", "UNASSESSED", "d4ace92f8bfcddfda9d32f33f4707cda6c1c3a5f2f34111322db621cfcf9a927",
     "4095b64d144b3d956d15be678263e0c2a83010e1"},
    {"directory_as_file", std::array<Edit, 3U>{Edit{352U, 4U, UINT64_C(32)}, Edit{}, Edit{}}, 1U, true,
     "raw file child offset", "UNASSESSED", "9b71f743c49ab94af28905d4c66b0582a5347f560883e5ff8300c4bceb74296f",
     "9ccf904ef4431a3071266a04634eb63d2e3e9c1b"},
    {"file_as_directory", std::array<Edit, 3U>{Edit{728U, 4U, UINT64_C(16)}, Edit{}, Edit{}}, 1U, true,
     "raw directory geometry", "UNASSESSED", "6882274663d8f6af5690f96ea3f2fc253f7e880c9c65037b615b673f84953a95",
     "bdc18de7d81e6f809b02c8385035a986fa19d366"},
    {"root_as_file", std::array<Edit, 3U>{Edit{240U, 4U, UINT64_C(32)}, Edit{}, Edit{}}, 1U, true,
     "raw root entry shape", "UNASSESSED", "093900dcd46fbb34d28365f11358e5b45f6dd73857e8d1381996d6e6438c457c",
     "31579cee0b3bd64208f6513495f90155f59a0c42"},
    {"security_ref", std::array<Edit, 3U>{Edit{732U, 4U, UINT64_C(0)}, Edit{}, Edit{}}, 1U, true,
     "raw security reference held", "UNASSESSED", "5f3900267edc419e28e91e4fef1f6a44a5a6c3a556e70d2bc7c3686d9ea91e76",
     "49df73097c6a5c9f8db1512223c6a7aafbb3f42f"},
    {"reserved_dentry", std::array<Edit, 3U>{Edit{744U, 1U, UINT64_C(1)}, Edit{}, Edit{}}, 1U, true,
     "raw reserved dentry held", "UNASSESSED", "3433110e3ac9c37c89dd476cd26fbe4d5d3acbc0a6148e814afac5400b2c8f14",
     "1c0a8a1d457dd9c7d1f0fa890dc88d4d406da9e3"},
    {"hardlink_reparse", std::array<Edit, 3U>{Edit{808U, 8U, UINT64_C(1)}, Edit{}, Edit{}}, 1U, true,
     "raw hardlink/reparse held", "UNASSESSED", "e793bee74f5e57a817ac9070df49d59e8efd4c577b3d518156b38bb5574106bc",
     "af97108ee82674a042efc4629bd86c91f54e43f2"},
    {"named_streams", std::array<Edit, 3U>{Edit{816U, 2U, UINT64_C(1)}, Edit{}, Edit{}}, 1U, true,
     "raw named streams held", "UNASSESSED", "64af06c5115c978b2e0dfddb81fe85d65e25d97db64c4e73be3dcacb01198500",
     "16e7c47fac7cae6a3cd6ad7dfb57b3f2c55fb904"},
    {"security_table", std::array<Edit, 3U>{Edit{228U, 4U, UINT64_C(1)}, Edit{}, Edit{}}, 1U, true,
     "raw security table held", "UNASSESSED", "75fffb174ad73f238a6c911dc86246c2b6ecb44cb75a631ac7d81bc54aa3bc75",
     "214d6dd21b90b4150a13ba6aea2be68fd94215aa"},
    {"metadata_digest", std::array<Edit, 3U>{Edit{886U, 1U, UINT64_C(138)}, Edit{}, Edit{}}, 1U, false,
     "classic stream resource digest mismatch", "UNASSESSED",
     "4245591e6d8afc348f4375eace00d6a2a6c4f0e40e52c7a72fe17442d6f9dc2e", "181b718252fd6c6c750c9b3d414c8fef652d3bbe"},
    {"unique_data_digest", std::array<Edit, 3U>{Edit{208U, 1U, UINT64_C(0)}, Edit{}, Edit{}}, 1U, false,
     "classic stream resource digest mismatch", "UNASSESSED",
     "07ed8f6db837da8665612ec9ef44c9b68e54cadb5ac4d8fc0ee59b3c49704f73", "c9dfb92deca6c18b8aa467ea770b4c7c4e1e6794"},
    {"refcount_short", std::array<Edit, 3U>{Edit{932U, 4U, UINT64_C(1)}, Edit{}, Edit{}}, 1U, false,
     "raw data reference count", "UNASSESSED", "1c03781655b3709cf64b860a89091d62f2133a75c4167b3b481e965d02cab56a",
     "b880a9eab3a363a5b0de95fc6680d6ed0c243861"},
    {"refcount_extra", std::array<Edit, 3U>{Edit{932U, 4U, UINT64_C(3)}, Edit{}, Edit{}}, 1U, false,
     "raw lookup reference closure", "UNASSESSED", "6e3ef2a38579f25c0780bf5f3d38663999f57326fa0549522f14d509979ea97b",
     "4e46fac7a0e17fd6a055a54e478860df4afbd8ef"},
}};
}  // namespace flitz::research::wim_streamed_ordinary_attributes_fixture
