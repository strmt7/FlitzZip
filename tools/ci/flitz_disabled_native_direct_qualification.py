"""Private GitHub-hosted qualification of the complete seven disabled direct targets.

Does not alter the production configuration or enable a provider lane. All raw
coverage, binaries and profiles stay in fresh runner-owned storage. Exact parent
and source carrier admission are bound to the reviewed one-shot qualification.
"""

import hashlib
import json
import math
import os
import re
import resource
import signal
import stat
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

EXPECTED_PARENT = "fcb9f61add7131399b6671f4f5536065118a1c8b"
EXPECTED_CHANGED = [
    ".github/scanner-local-exact-reviews.json",
    ".github/workflows/flitz-zip-native-direct-qualification.yml",
    ".github/workflows/security-code-scanning.yml",
    "tools/ci/flitz_disabled_native_direct_qualification.py",
    "tools/ci/test_disabled_direct_qualification.py",
]
QUALIFICATION_PATHS = [
    ".github/workflows/flitz-zip-native-direct-qualification.yml",
    "tools/ci/flitz_disabled_native_direct_qualification.py",
    "tools/ci/flitz_python_static_roles.json",
    "tools/ci/test_disabled_direct_qualification.py",
]
CONTEXT_ONLY_PATHS = [".github/scanner-local-exact-reviews.json", ".github/workflows/security-code-scanning.yml"]
QUALIFICATION_AUTHORITY_PATHS = sorted(QUALIFICATION_PATHS + CONTEXT_ONLY_PATHS)
EXPECTED_CHANGED_PATHS = [
    ".github/scanner-local-exact-reviews.json",
    ".github/workflows/flitz-zip-native-direct-qualification.yml",
    ".github/workflows/security-code-scanning.yml",
    "tools/ci/flitz_disabled_native_direct_qualification.py",
    "tools/ci/test_disabled_direct_qualification.py",
]
CONFIG_PIN4 = [
    29590,
    "0dc0d3afd3636914bdd418e8b488b148a715992ec7d7c937fc4166d0c79493c8",
    "f41a98253c940bdfd7f57e1500282a9ee0a2bfb6",
    "1cc07d13d9a7f9be7d94931d113024e193f4c2bcaf06ba445d9c8e6a249a532d",
]
EXACT_DONOR_PIN4 = {
    "tools/ci/flitz_coverage_produce.py": [
        69986,
        "931eaf8c49d6669d0f2c734217a3a0806478dbd59e923bf7a4eca0c8ceebc159",
        "d9f7d88aaba8e0ca7df45e48d2799cbe37a293be",
        "44f0585af39823fca7cf63d2b044edad171676ae4251e0adc575b817f3a5fc5f",
    ],
    "tools/ci/flitz_coverage_validate.py": [
        27901,
        "b5843ba1edcda7a321f3bd5caabaea1180601195408f659dbfce3babbaa12849",
        "e4e797d0604c329f5f96f2736c1f7aa1149fd130",
        "79c147bf5740bed1a4f817933c90b00f7cc1fcad0f0bff9db6ec6f6db35cac70",
    ],
}
EXACT_SOURCE = {
    "clean_product/flzip_raw_contract.cpp": {
        "class": "test",
        "pin4": [
            5617,
            "66eee43a583df63d050f6a410af6a520e429e99d5a4705730f8ee270a2d2dd25",
            "b66056ccf32f6881dddb908b00be4e11890e1926",
            "5c20e7a1096d8a9b3fc95b6a4bfc62d448182bf4bef564fda6a1e5cc992f9bc1",
        ],
    },
    "clean_product/flzip_raw_core.cpp": {
        "class": "maintained",
        "pin4": [
            5691,
            "75d6cca6777df646063ff74ce5dc1896236798827db46c2c520bf037aa1191dd",
            "aa592ac9b97c87a14cbfbaadf320754e9e5e3f1f",
            "5a60824a13424622ebdc16926cee29391b63486287507054da5e768b6461e8b2",
        ],
    },
    "clean_product/flzip_raw_core.hpp": {
        "class": "maintained",
        "pin4": [
            1251,
            "92bb57438f81040e003359f8645c2451e0b4038f2b9c6d63ea17ad18bf547710",
            "a6ce34a8f29921b6e1506dec00dd4b3f35176100",
            "8ed944dddd4124338db37c7f271c1eadbc904ba9ad0ee86b737b256242e2b039",
        ],
    },
    "clean_product/flzip_raw_cross_contract.cpp": {
        "class": "test",
        "pin4": [
            8744,
            "5603b08dcbb08f57021be7dc9d57042fe4cca31b7deaf871146a70d655e21bb9",
            "d18957f767b56f5a54197b5011061c18860b4450",
            "b59b1863c907b8fa9a99861788c33ad7855f464a279df34b3adb5b187df563c7",
        ],
    },
    "clean_product/flzip_raw_extract.cpp": {
        "class": "maintained",
        "pin4": [
            2085,
            "a4a0fb76c9b7bac079ccc6f55452ed2d5e262c052397a5553d75baefe5f3eb09",
            "62b1c1d4fff7d1c0e638338dac4141e99679692b",
            "b50c96afb882cd7a3b3764160f907b837e7017653cb2c5f5563163454c2fb828",
        ],
    },
    "clean_product/flzip_raw_extract.hpp": {
        "class": "maintained",
        "pin4": [
            6808,
            "9d9e00410aaea326a14f17b4216883da87ea42c3d351d6d595b66555c4b9fe22",
            "339a23e509d300ebdc9db33aa27b67ca930ac720",
            "aea6fc9e910b9e54a8971eabd47f3e5102a0000dc81468654b69c5aa82b96fa4",
        ],
    },
    "clean_product/flzip_raw_extract_contract.cpp": {
        "class": "test",
        "pin4": [
            35994,
            "d64ac19b2e82db006dd7c539d0833d30da8b7124f90b23b12afc9d21c25ce4ac",
            "e64a9d3c8c369f00ec6f11507e8d7f13f39ad02e",
            "a4548c77b9b40ebda787f384da9191a470161a6524173abf16e7cf5a9d353296",
        ],
    },
    "clean_product/flzip_raw_extract_controller.hpp": {
        "class": "maintained",
        "pin4": [
            16615,
            "493a614330711e429804be3a7fe37c6d509592dc410c087be3d57e90f931092d",
            "a1c1a505f4c5a1e35574aa488871e41770930dd2",
            "be7bd08cf8f73c0a6164ee05bc05e8f7e08ed7c31b94ff42b7302b2a96e46c88",
        ],
    },
    "clean_product/flzip_raw_extract_native_tree.hpp": {
        "class": "maintained",
        "pin4": [
            32053,
            "8e407976b941c292cd03020fb0fa1d6f97d79853990e3f10bf5171f49add0eb6",
            "3e8df6af1a08c93b09b6cb8be6fdd6b3db3bcf92",
            "fb0bd03c4cf051845f69c10cd30ec0ba64f07f4d7c05563e83eda82544b47792",
        ],
    },
    "clean_product/flzip_raw_extract_native_tree_contract.cpp": {
        "class": "test",
        "pin4": [
            22362,
            "5224a2199408a621f03eeef3c87c2443d18965a42dd6d23fed9730596111b7ae",
            "27c07e249ac840cacb1a6001bf5fe3b0463c59f8",
            "91bc08fbe90b1420626d70b08dbd298aa2dc88fe9ad8ac1f6b5f8171988a013d",
        ],
    },
    "clean_product/flzip_raw_extract_win32_directory_records.hpp": {
        "class": "maintained",
        "pin4": [
            6856,
            "a1a6586a47b06b70a2a8b20075df6e4266dd23ddfc1e5ecf2b2ce7f536f5d912",
            "1b2ceec16ed3140e849bfc6683dd4c3bbf6f88a0",
            "e37fb7250fa36139173ae89c25e02bafdeeff0b04ab196b8ad469e6bbb4c569e",
        ],
    },
    "clean_product/flzip_raw_extract_win32_directory_records_contract.cpp": {
        "class": "test",
        "pin4": [
            8155,
            "4d513b74744aab41c2e2b74fabbb48846845d78464825c8e17290005022a8eee",
            "1670120bc059035cc35f038a63e8ab7a03be7a6a",
            "c9a5d468b5d1b452494c5befdcffac8367821c75c22904337ac75bc41ada6839",
        ],
    },
    "clean_product/flzip_raw_multi.cpp": {
        "class": "maintained",
        "pin4": [
            15362,
            "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
            "246d2652aab1e5f1a209ce678f647595d4a6f3e8",
            "9d557de3b6bf542e33844526a5610e513a2976e7a23a1875ff621774e0d7633c",
        ],
    },
    "clean_product/flzip_raw_multi.hpp": {
        "class": "maintained",
        "pin4": [
            2451,
            "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
            "a084e48f5dace8510504e98f32ebc8ebde205bac",
            "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7",
        ],
    },
    "clean_product/flzip_raw_v3_fixture_restore.hpp": {
        "class": "test",
        "pin4": [
            2738,
            "7e60eb3aedb69afd9e0e7000913557769e8758a4cacb953b2128610c539f2a9b",
            "f40701bab1edb3418c80d267143f0ac63b632cbb",
            "300d8b8c37788e38206eaa8f251f8c5da113f7d1557fce04680a71bce105b124",
        ],
    },
    "research/common_cpu_block/block_codec_v1.cpp": {
        "class": "maintained",
        "pin4": [
            27906,
            "c8a5ae8e77ea326d8fbf3b2270e1ca9cc3a4f4473634a8f5633ed457424e088f",
            "245a449a0f03cf285018bb98ac882959bb91de63",
            "cfc52ed7d29de11450405189352965fd579170651d26008b656b2efe2420f19a",
        ],
    },
    "research/common_cpu_block/block_codec_v1.hpp": {
        "class": "maintained",
        "pin4": [
            3194,
            "4f141e3f81a536f1ab9c6c5969e69758e8d1ac2bc55883c8608578b6fd771dbe",
            "06545be99f7c6cdb443975399cf35a467ccb49dd",
            "bf49ec46d0591f331bd946991e1625e3698860a21952ffd1f7a1e4a5e00eda4f",
        ],
    },
    "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": {
        "class": "maintained",
        "pin4": [
            837,
            "0426453b861402b385ca0fb3972e9e6c2b84d29890923a495c37c0a7bd51bdee",
            "1a4d803d611714763970b29cf3f3f1b517b5814a",
            "5a1951eea3c941355bd0baddf64bc3c8cdd3b1e40006a51c187865f85281ae13",
        ],
    },
    "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp": {
        "class": "test",
        "pin4": [
            9711,
            "51bafa22e88261988090e46e838ed2fa44fbdea7ac5277ec054403bf8266434f",
            "4bfc75d4643e7c9a1b50725eda35ddb53144fc5d",
            "371936c515c1a42f93e00e90f876f2cbf1c3f1f9cb08f2be6dca8a4fee20f743",
        ],
    },
    "research/common_cpu_block/block_codec_v1_public_consumer.cpp": {
        "class": "test",
        "pin4": [
            570,
            "35404f3d3cb29b8d8694aa489be1e490aaed1e21598e5329595d66297fc838eb",
            "a6e3a012af915604677f91156cceea25969f882c",
            "17b200015c8c9430efa444e30303d97cdb8589c162886427a61b7082715ee59c",
        ],
    },
    "research/common_cpu_block/block_codec_v1_test_fixtures.hpp": {
        "class": "test",
        "pin4": [
            15165,
            "99abf6fdc1768725b5cd49017d6c0ef749005f9ba51cd3c25e7a498269db0f25",
            "5b48d24f22261a64cb5b99e50b2a2689aaff2f80",
            "172b74ae151e79437ea8e6d5469371e785331971667f925266507c62a2e69bfd",
        ],
    },
    "research/common_cpu_block/block_codec_v1_tests.cpp": {
        "class": "test",
        "pin4": [
            32281,
            "0b26bc7d5dc900a13fa2846918cf20705dbd46750f660ef527c9b1b0b45b4138",
            "d71ffffe239ad66dda8dd774d22e2b6b1beb9448",
            "9c4c5600dad53862e900cf61f7dbb8635c9a66bf074b23711d2dc71c0a9c9a6f",
        ],
    },
    "research/common_cpu_block/block_codec_v1_wire.hpp": {
        "class": "maintained",
        "pin4": [
            9047,
            "870c1c8ffda16a3132810133a09bc1bbe2fe3ea167637c98a5805dd4be3aa908",
            "f759769e9cfe03dfc99c2161539b0ea15a3ba4b8",
            "fe22d2fd27d83cfc4f6fd488b58709a764a99537645bb7fe1d914cc92dfc3344",
        ],
    },
    "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": {
        "class": "maintained",
        "pin4": [
            11466,
            "467eb3d021385715954c74b1a15427eb105045836ded53ef49e6c869bac44214",
            "da2f1cb4184f03071603e04c36b7f468e1b78947",
            "636a138aa7185fd6d1c1d6071addeaeb02ed4ac19448a552b9e764e1812471ee",
        ],
    },
    "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            10869,
            "fd3f853b0642b07ad29f536b64e85c850066e17a882e05e95345fbfb914296af",
            "4e63173d4cf8ef3dddc8f55a9bc0c9bc0358e293",
            "24cbe2388656d68ef39d853f0264d35e77164652a0bf13b22973d5824e65c668",
        ],
    },
    "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": {
        "class": "maintained",
        "pin4": [
            14012,
            "3f65130e6f52121fde79b9981b2875cfe3f84a2cabc5ff4063f5eac34c86b6d5",
            "2d68de0a9e3ffe685f42341f376bf0682bc14253",
            "288daa9631a3a1c62480522f63552a72ed15c87eac80e969c810f6b0048de5ad",
        ],
    },
    "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": {
        "class": "maintained",
        "pin4": [
            1308,
            "5add6c1f5de679dbb35c6751b99e6519162eac5ecc17c6c338f1f1a9d5e604e6",
            "8b16600ac07d0cf4c7384184baec21f5661c0f2a",
            "4e67baed39020dee4f3d570fc1541088cfc0c1f87f63f751f60807d2e097b26e",
        ],
    },
    "research/decimal_lane/context_rank/context_rank_frame.hpp": {
        "class": "maintained",
        "pin4": [
            11003,
            "60b9be936defadd2d1d7ee661ea2566c2d5a98881ca7d74c39fc14fe4badc18d",
            "f457dd1295f90e94af005826789d6ed2b1c55b03",
            "21117d058b8319ee4c906dc181a2070c73e9dcb96e5dfc77f1a7ae55780957d5",
        ],
    },
    "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            11312,
            "11a83e720194730cdadcb663fbaab2a4d1a0126ffaab94787c63077f49e80575",
            "6b20951464ae566a08d26b3459799d220d17661b",
            "9ce9e805c621d807cb8fbd1674ccc334e4f5b564cda377c1adcf60653e3de59e",
        ],
    },
    "research/decimal_lane/context_rank/context_rank_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            12302,
            "a73e03dd90074ee96255c77852af45619d378ea64d17ec934ac9e1a99ab9d1c3",
            "d6f18dae8473c59e2afae37e674c864083cc7b29",
            "9c248ca1a158b33fc1d732f13bd5bb9b1b82c0a55d9fc69fc85fb5cfbbc83bdf",
        ],
    },
    "research/decimal_lane/context_rank/context_rank_reference.hpp": {
        "class": "maintained",
        "pin4": [
            15402,
            "b12de86c4eaccb9c9565152076715a7a15ab3f2e31d926319eba2366404ad5a2",
            "d5a63ae41d4e1ad0420d6c640213c4ef06757ef9",
            "449deeb512eb8b23126d5475cf9056d50bc8b816f4d9576db6b4cd122e297a3a",
        ],
    },
    "research/decimal_lane/context_rank/cr_jl_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            16867,
            "f8c4de6038ecd04def57cae534dd03bf226981d128b78ba7fbd39062a7890627",
            "c19248ddd6e88e340c39cec30a4f27e1e1d5f77a",
            "5c4592dad3ca8f029594a2a4fffe4ddf364294c3fe01a062fedba924a84f01e7",
        ],
    },
    "research/decimal_lane/context_rank/cr_jl_reference.hpp": {
        "class": "maintained",
        "pin4": [
            16576,
            "0a02a766ab47697089be0a8257287a8171c74a096cd7a6af5646e80bc815e6b2",
            "07968dcdfb5a8288232c3c4830fd62619bd763b4",
            "859e337c8350a6c0d56a0f463ba645da47934ebf61cec186f26366a40a44f56e",
        ],
    },
    "research/decimal_lane/context_rank/cr_jl_types.hpp": {
        "class": "maintained",
        "pin4": [
            1579,
            "2dd255743f43df0829cea98c5f6f7d8a72c53c4537b5059cd71f4072c3cd1c65",
            "58b22e22c6ec20470b6c70f9e65af310c8145fe2",
            "26bf9ad8df58681be6b2544357375f4a56d14b669083c90f82dbcf63322f2024",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": {
        "class": "maintained",
        "pin4": [
            18753,
            "150b662c71824f8af544997ab4b92112c220cb6f37c96ccecbc589609bc3d4d5",
            "e128986bb8023adf7921425ccf27a86a0883f3f6",
            "40e0ad5342b32aa2dc9d35995f6073f8ba7b8b3541aa7caef37bdd8daa9afea0",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            19065,
            "1906b22e3c34689169e1af19bae66f89792ca60594aa744efbcc41844eadffc0",
            "4ac89f06549cd67a1a9cb636f41df5d28363f1d4",
            "607d3d3f53556e309146f5270b100ca62ad91bc2f4a35bfe3637e126533b4a44",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": {
        "class": "maintained",
        "pin4": [
            16072,
            "975b2d7e8d346ccd777a895a7ca09af1737a14b7f68871af45c23b3d8fb641eb",
            "81da2c6a6857bcdcf160e1ccc9714a315ec62330",
            "be075053e5e675621782b61cc4475f7e5bdac2d7c1da0a46bca673f732413b45",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            15647,
            "120e1a5268f1e3e64d852db0bc355f41ffd8a6e8c8b90819bc32fbc0d5bc0b7e",
            "6c097a5e156fbe4d877c349286bd681fbcc9fe6f",
            "ed624706eb71186e0ebd2201601421feb49322ae210efadb8547c4fdcc678ebb",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            18893,
            "c1838a4b1eb2a56ae37c7802cd6410f4c0c346be40aaa8a9534558f3c01e308a",
            "212b748b26c3b435221012a290c1eb1f142a7266",
            "495ef6ac6d4c2f294e7935307c10b361b92c1a985cf7ef75741bb358061343bc",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": {
        "class": "maintained",
        "pin4": [
            18339,
            "cf3a81814f4e09a87a4280496140b16541ecb1bdb034b8a36e050fb2ddf45423",
            "92b89ee2914b745b6757d327519f94a74baf7e5f",
            "808d6eef9657dc09b082cc588fcb3576602eba7bf17662400290e9390216c68d",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": {
        "class": "maintained",
        "pin4": [
            11826,
            "85afb195a08e614ca8ddc85006812766903dfbaf899404fa783b71e49fee26ec",
            "35a24a9d875631706a504aabc68436c3ae8a13e7",
            "7aa96ec9e35a33cc2d5ce0760fe5304dd573ff95be7794899c99810f34f3b120",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            11509,
            "10352a4984b359c54a795e29a96dc165e082831e8b15e9854592fcf334469480",
            "0ee50e7e3200c6a9bdeab894ac6c53eb917fe81d",
            "18ca04d87ed9d2cac96844896431d27c1c5ce65d0695f74e3261011d24036264",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            17566,
            "7344c479f733d233decfe773fca762060b9bacb741f296e6c61cbee0d94bbc5e",
            "e89166c9a8a71082ef56b56d9143491cd42e9211",
            "099cd7ca3ca0279a9b1949dd5442149d6c5da3cc48dbca5174bf024a8fed8cec",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": {
        "class": "maintained",
        "pin4": [
            17894,
            "45b95d0d02a15a779cf4e6d2a8dd38b846a0aafc6d07d5b127fd3fde71474e09",
            "7c1e8a5c37848c0eee7498812ba2b234270d655c",
            "0c8a98a11f6b99a95f09c295fb643452023b353ef76ed305f4144b3c748d900e",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": {
        "class": "maintained",
        "pin4": [
            18646,
            "fa8e60e1313a32b5970ae3d57400d16f0917765a618e73f838962af657504eeb",
            "f4e43637c14e04eb6744eaa88e05825374ba0cf3",
            "56cdfb168efb8c821f5006af52e5c7da0e529cf7eb3c9be78c36408c395823e7",
        ],
    },
    "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            17087,
            "c06db97dcbfdaf3d1bdfbba8be804112e042c190ee6ff06e150ccc27dd5733ab",
            "39e1b96aee9bcc6d167247ae2667c88fe4b6d2c0",
            "cea7485fba3df72c724373488d2330c2de99b685d3a418c959857c323a4fbc00",
        ],
    },
    "research/decimal_lane/context_rank/cr_jt_oracle.hpp": {
        "class": "maintained",
        "pin4": [
            13366,
            "36993df8a686b4aea41e0b28083de69997fe33bc1871a21825acd5937b8c7575",
            "91163a444bb3a590d9ec52d1646859a3b0106dde",
            "5cb037e05785ca8a1ec5e49503f6570354191ac674466a4b2807bd8144328aae",
        ],
    },
    "research/decimal_lane/context_rank/cr_jt_reference.hpp": {
        "class": "maintained",
        "pin4": [
            14102,
            "64a8bf7bdb47c9cd4c6726b72aa2fb0e967b275242d5234b7a0e1676db40be45",
            "67512f03d919b60bbc7e526f8e7cbbfe36a0d26a",
            "4c664660f7ea196586e2fe2ca23a3470278da3c9846129de95f659e2e0c7c51a",
        ],
    },
    "research/decimal_lane/context_rank/cr_jt_types.hpp": {
        "class": "maintained",
        "pin4": [
            2258,
            "0ba6b7b001d4ff8b79fe9fdb742ff551c9761a977a12d5285eaea7d72e3bdff9",
            "0a0e731f9fb55e3a2bb1d7d58e8826f3e4ab66a8",
            "08f5bf72579cea35853d7edb4ee8baf5cdd99e271053e996a7fd7199fbaf4795",
        ],
    },
    "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": {
        "class": "maintained",
        "pin4": [
            22230,
            "cf21ef973b481e3ff59ebf24a4a97cfc4a92f23048836ea511fb22c6e8df673b",
            "dc19a5ab6e46878a377aaf06fc7855413c80e737",
            "7207802f4af0f124bb51effae16684b85f36cc5ff8f2d9d17d56757826083aac",
        ],
    },
    "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": {
        "class": "maintained",
        "pin4": [
            4031,
            "a8674defbd19a3b5844d5347af5ad4194b38a0c205cea64d3280956e4277553d",
            "979dc9dbd953a5645bb9d5788344b6bb97dbdd4b",
            "b38a79303135418e632584b5b9bf5b21cec8888c08416e53d4b4c6cc646427c0",
        ],
    },
    "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": {
        "class": "maintained",
        "pin4": [
            2199,
            "9e2cb1dde3919306bb7dedcd53ff7d7bc8517b92964607aead5f2224a94e77e9",
            "5330a1e8f5ba42e981055a713f7d050c561bdb08",
            "069c78fd712076b4b321217f4469be3bf1e06665f4a1de04cb2c3c55a806b28f",
        ],
    },
}
EXACT_TARGETS = [
    {
        "lane": "linux-clean-raw-extract",
        "target": {
            "arguments": [[]],
            "link_flags": ["-fno-lto"],
            "name": "clean-raw-v1",
            "sources": [
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_core.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_contract.cpp",
                },
            ],
        },
        "unit_closures": [
            ["clean_product/flzip_raw_core.cpp", "clean_product/flzip_raw_core.hpp"],
            ["clean_product/flzip_raw_contract.cpp", "clean_product/flzip_raw_core.hpp"],
        ],
    },
    {
        "lane": "linux-clean-raw-extract",
        "target": {
            "arguments": [["--neutral"]],
            "link_flags": ["-fno-lto"],
            "name": "clean-raw-v3-cross",
            "sources": [
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_core.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_cross_contract.cpp",
                },
            ],
        },
        "unit_closures": [
            ["clean_product/flzip_raw_core.cpp", "clean_product/flzip_raw_core.hpp"],
            [
                "clean_product/flzip_raw_core.hpp",
                "clean_product/flzip_raw_cross_contract.cpp",
                "clean_product/flzip_raw_v3_fixture_restore.hpp",
            ],
        ],
    },
    {
        "lane": "linux-clean-raw-extract",
        "target": {
            "arguments": [[]],
            "link_flags": ["-fno-lto"],
            "name": "clean-raw-extract",
            "sources": [
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_multi.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_extract.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_extract_contract.cpp",
                },
            ],
        },
        "unit_closures": [
            ["clean_product/flzip_raw_multi.cpp", "clean_product/flzip_raw_multi.hpp"],
            [
                "clean_product/flzip_raw_extract.cpp",
                "clean_product/flzip_raw_extract.hpp",
                "clean_product/flzip_raw_extract_controller.hpp",
                "clean_product/flzip_raw_multi.hpp",
            ],
            [
                "clean_product/flzip_raw_extract.hpp",
                "clean_product/flzip_raw_extract_contract.cpp",
                "clean_product/flzip_raw_multi.hpp",
            ],
        ],
    },
    {
        "lane": "linux-clean-raw-extract",
        "target": {
            "arguments": [[]],
            "link_flags": ["-fno-lto"],
            "name": "clean-raw-tree",
            "sources": [
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_multi.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_extract.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_extract_native_tree_contract.cpp",
                },
            ],
        },
        "unit_closures": [
            ["clean_product/flzip_raw_multi.cpp", "clean_product/flzip_raw_multi.hpp"],
            [
                "clean_product/flzip_raw_extract.cpp",
                "clean_product/flzip_raw_extract.hpp",
                "clean_product/flzip_raw_extract_controller.hpp",
                "clean_product/flzip_raw_multi.hpp",
            ],
            [
                "clean_product/flzip_raw_extract.hpp",
                "clean_product/flzip_raw_extract_native_tree.hpp",
                "clean_product/flzip_raw_extract_native_tree_contract.cpp",
                "clean_product/flzip_raw_multi.hpp",
            ],
        ],
    },
    {
        "lane": "linux-clean-raw-extract",
        "target": {
            "arguments": [[]],
            "link_flags": ["-fno-lto"],
            "name": "clean-raw-records",
            "sources": [
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_multi.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_extract.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["clean_product"],
                    "path": "clean_product/flzip_raw_extract_win32_directory_records_contract.cpp",
                },
            ],
        },
        "unit_closures": [
            ["clean_product/flzip_raw_multi.cpp", "clean_product/flzip_raw_multi.hpp"],
            [
                "clean_product/flzip_raw_extract.cpp",
                "clean_product/flzip_raw_extract.hpp",
                "clean_product/flzip_raw_extract_controller.hpp",
                "clean_product/flzip_raw_multi.hpp",
            ],
            [
                "clean_product/flzip_raw_extract.hpp",
                "clean_product/flzip_raw_extract_native_tree.hpp",
                "clean_product/flzip_raw_extract_win32_directory_records.hpp",
                "clean_product/flzip_raw_extract_win32_directory_records_contract.cpp",
                "clean_product/flzip_raw_multi.hpp",
            ],
        ],
    },
    {
        "lane": "linux-common-v1",
        "target": {
            "arguments": [[]],
            "link_flags": ["-fno-lto"],
            "name": "common-v1-correctness",
            "sources": [
                {
                    "defines": ["FLITZ_RAM_CLEAN_PHRASE_PROFILE=1"],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": [
                        "research/common_cpu_block",
                        ".",
                        "research/decimal_lane/context_rank",
                        "research/decimal_lane/adaptive_context",
                        "research/private_app_cpu/owned_clean_phrase",
                    ],
                    "path": "research/common_cpu_block/block_codec_v1.cpp",
                },
                {
                    "defines": [],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": ["research/common_cpu_block"],
                    "path": "research/common_cpu_block/block_codec_v1_public_consumer.cpp",
                },
                {
                    "defines": ["FLITZ_RAM_CLEAN_PHRASE_PROFILE=1"],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": [
                        "research/common_cpu_block",
                        ".",
                        "research/decimal_lane/context_rank",
                        "research/decimal_lane/adaptive_context",
                        "research/private_app_cpu/owned_clean_phrase",
                    ],
                    "path": "research/common_cpu_block/block_codec_v1_tests.cpp",
                },
            ],
        },
        "unit_closures": [
            [
                "research/common_cpu_block/block_codec_v1.cpp",
                "research/common_cpu_block/block_codec_v1.hpp",
                "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
                "research/common_cpu_block/block_codec_v1_wire.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
                "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
                "research/decimal_lane/context_rank/context_rank_frame.hpp",
                "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp",
                "research/decimal_lane/context_rank/context_rank_oracle.hpp",
                "research/decimal_lane/context_rank/context_rank_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jl_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_types.hpp",
                "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jt_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jt_reference.hpp",
                "research/decimal_lane/context_rank/cr_jt_types.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
            ],
            [
                "research/common_cpu_block/block_codec_v1.hpp",
                "research/common_cpu_block/block_codec_v1_public_consumer.cpp",
            ],
            [
                "research/common_cpu_block/block_codec_v1.hpp",
                "research/common_cpu_block/block_codec_v1_test_fixtures.hpp",
                "research/common_cpu_block/block_codec_v1_tests.cpp",
                "research/common_cpu_block/block_codec_v1_wire.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
                "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
                "research/decimal_lane/context_rank/context_rank_frame.hpp",
                "research/decimal_lane/context_rank/context_rank_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_types.hpp",
                "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
                "research/decimal_lane/context_rank/cr_jt_reference.hpp",
                "research/decimal_lane/context_rank/cr_jt_types.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
            ],
        ],
    },
    {
        "lane": "linux-common-v1",
        "target": {
            "arguments": [[]],
            "link_flags": ["-fno-lto"],
            "name": "common-v1-fast-nomatch",
            "sources": [
                {
                    "defines": ["FLITZ_RAM_CLEAN_PHRASE_PROFILE=1"],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": [
                        "research/common_cpu_block",
                        ".",
                        "research/decimal_lane/context_rank",
                        "research/decimal_lane/adaptive_context",
                        "research/private_app_cpu/owned_clean_phrase",
                    ],
                    "path": "research/common_cpu_block/block_codec_v1.cpp",
                },
                {
                    "defines": ["FLITZ_RAM_CLEAN_PHRASE_PROFILE=1"],
                    "flags": [
                        "-Wall",
                        "-Wextra",
                        "-Wpedantic",
                        "-Wconversion",
                        "-Wsign-conversion",
                        "-Wshadow",
                        "-Werror",
                    ],
                    "includes": [
                        "research/common_cpu_block",
                        ".",
                        "research/decimal_lane/context_rank",
                        "research/decimal_lane/adaptive_context",
                        "research/private_app_cpu/owned_clean_phrase",
                    ],
                    "path": "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp",
                },
            ],
        },
        "unit_closures": [
            [
                "research/common_cpu_block/block_codec_v1.cpp",
                "research/common_cpu_block/block_codec_v1.hpp",
                "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
                "research/common_cpu_block/block_codec_v1_wire.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
                "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
                "research/decimal_lane/context_rank/context_rank_frame.hpp",
                "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp",
                "research/decimal_lane/context_rank/context_rank_oracle.hpp",
                "research/decimal_lane/context_rank/context_rank_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jl_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_types.hpp",
                "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jt_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jt_reference.hpp",
                "research/decimal_lane/context_rank/cr_jt_types.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
            ],
            [
                "research/common_cpu_block/block_codec_v1.hpp",
                "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
                "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp",
                "research/common_cpu_block/block_codec_v1_test_fixtures.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
            ],
        ],
    },
]
REPO = "strmt7/FlitzZip"
ACTIVE = False
MUTATION = False


def need(ok):
    if not ok:
        raise ValueError("disabled-direct-qualification-hold")


def wire(x):
    return (json.dumps(x, sort_keys=True, ensure_ascii=True, separators=(",", ":"), allow_nan=False) + "\n").encode(
        "ascii"
    )


def digest(b):
    return hashlib.sha256(b).hexdigest()


def pin4(b):
    f = b"blob " + str(len(b)).encode() + b"\0" + b
    return [len(b), digest(b), hashlib.sha1(f, usedforsecurity=False).hexdigest(), digest(f)]


def capacity(path):
    free = os.statvfs(path)
    avail = next(
        int(line.split()[1])
        for line in Path("/proc/meminfo").read_text().splitlines()
        if line.startswith("MemAvailable:")
    )
    need(avail >= 6 * 1024 * 1024 and free.f_bavail * free.f_frsize >= 8 * 1024**3 and os.getloadavg()[0] <= 4)


def identity(m):
    return (m.st_dev, m.st_ino, m.st_mode, m.st_nlink, m.st_uid, m.st_gid, m.st_size, m.st_ctime_ns, m.st_mtime_ns)


def regular(path, cap):
    need(path.is_absolute() and ".." not in path.parts)
    m = path.lstat()
    need(stat.S_ISREG(m.st_mode) and m.st_nlink == 1 and 0 <= m.st_size <= cap and path.resolve(strict=True) == path)
    return m


def held_bytes(path, cap):
    before = regular(path, cap)
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    try:
        need(identity(os.fstat(fd)) == identity(before))
        n = before.st_size
        raw = os.pread(fd, n, 0)
        need(
            len(raw) == n
            and os.pread(fd, 1, n) == b""
            and os.pread(fd, n, 0) == raw
            and os.pread(fd, 1, n) == b""
            and identity(os.fstat(fd)) == identity(before)
        )
    finally:
        os.close(fd)
    need(identity(regular(path, cap)) == identity(before))
    return raw


def owned_file(path, body):
    global ACTIVE
    ACTIVE = True
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400)
    try:
        initial = os.fstat(fd)
        need(
            stat.S_ISREG(initial.st_mode)
            and initial.st_nlink == 1
            and initial.st_size == 0
            and identity(initial) == identity(path.lstat())
        )
        n = 0
        while n < len(body):
            x = os.write(fd, body[n:])
            need(x > 0)
            n += x
        os.fsync(fd)
        final = os.fstat(fd)
        need(
            identity(final)[:6] == identity(initial)[:6]
            and final.st_size == len(body)
            and identity(final) == identity(path.lstat())
        )
    finally:
        os.close(fd)
    need(held_bytes(path, len(body)) == body and identity(path.lstat()) == identity(final))
    ACTIVE = False


def run(argv, root, env, work, label, timeout, cap=128 * 1024 * 1024):
    global ACTIVE
    capacity(work)
    need(
        type(argv) is list
        and all(type(x) is str and "\0" not in x for x in argv)
        and 0 < timeout <= 300
        and 0 < cap <= 128 * 1024 * 1024
        and re.fullmatch(r"[a-z0-9-]+", label)
    )
    out = work / (label + ".out")
    err = work / (label + ".err")
    need(not out.exists() and not err.exists())

    def limits():
        resource.setrlimit(resource.RLIMIT_AS, (5 * 1024**3, 5 * 1024**3))
        resource.setrlimit(resource.RLIMIT_FSIZE, (cap, cap))
        resource.setrlimit(resource.RLIMIT_CPU, (timeout, timeout))

    ACTIVE = True
    fds = []
    initial = []
    final = []
    captures = []
    try:
        for path in (out, err):
            fd = os.open(path, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
            fds.append(fd)
            m = regular(path, cap)
            need(m.st_size == 0 and identity(os.fstat(fd)) == identity(m))
            initial.append(identity(m))
        need(initial[0][:2] != initial[1][:2])
        p = subprocess.Popen(
            argv,
            cwd=root,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=fds[0],
            stderr=fds[1],
            start_new_session=True,
            close_fds=True,
            preexec_fn=limits,
        )
        try:
            rc = p.wait(timeout=timeout)
        except BaseException:
            # This exact newly-owned process group may be stopped; even a known
            # later terminal cannot repair the original ambiguous completion.
            try:
                if p.poll() is None and os.getpgid(p.pid) == p.pid:
                    os.killpg(p.pid, signal.SIGKILL)
                    p.wait(timeout=5)
            except BaseException:
                pass
            raise
        need(type(rc) is int and 0 <= rc <= 255 and rc != 79)
        try:
            os.killpg(p.pid, 0)
        except ProcessLookupError:
            pass
        else:
            raise RuntimeError("qualification-group-retained")
        # Both terminal identities and extents precede either body read.
        for path, fd, first in zip((out, err), fds, initial, strict=True):
            m = regular(path, cap)
            need(identity(m)[:6] == first[:6] and identity(os.fstat(fd)) == identity(m))
            final.append(identity(m))
        for path, fd, m in zip((out, err), fds, final, strict=True):
            n = m[6]
            body = os.pread(fd, n, 0)
            need(
                len(body) == n
                and os.pread(fd, 1, n) == b""
                and os.pread(fd, n, 0) == body
                and os.pread(fd, 1, n) == b""
                and identity(os.fstat(fd)) == m
                and identity(path.lstat()) == m
            )
            captures.append(body)
        need(
            all(
                identity(os.fstat(fd)) == m and identity(path.lstat()) == m
                for path, fd, m in zip((out, err), fds, final, strict=True)
            )
        )
    finally:
        for fd in fds:
            os.close(fd)
    need(all(identity(path.lstat()) == m for path, m in zip((out, err), final, strict=True)))
    ACTIVE = False
    need(rc == 0)
    return (
        captures[0],
        captures[1],
        {
            "natural_rc": rc,
            "group_closed": True,
            "stdout_pin4": pin4(captures[0]),
            "stderr_pin4": pin4(captures[1]),
            "argv_sha256": digest(wire(argv)),
        },
    )


def normalize(raw, root, paths):
    need(raw.endswith(b"\n") and b"\r" not in raw and b"\0" not in raw)
    aliases = {}
    for path in paths:
        for spelling in (path, str(root / path)):
            need(spelling not in aliases or aliases[spelling] == path)
            aliases[spelling] = path
    out = []
    for line in raw.splitlines():
        if line.startswith(b"SF:"):
            key = line[3:].decode("utf-8", "strict")
            need(key in aliases)
            line = b"SF:" + aliases[key].encode("ascii")
        out.append(line)
    return b"\n".join(out) + b"\n"


METRICS = ("branches", "functions", "instantiations", "lines", "mcdc", "regions")
PROFILE_LABELS = (
    "Total functions",
    "Maximum function count",
    "Maximum internal block count",
    "Total number of blocks",
    "Total count",
)
RAW_MARKERS = {
    "clean-raw-v1": (
        b"ZIP_CLEAN_RAW_V1 state=PASS synthetic_cases=4 logical=65551 oracle_exact=4 refused=28 "
        b"no_legacy_link=1 native=0 store=0\n"
    ),
    "clean-raw-v3-cross": (
        b"ZIP_CLEAN_RAW_CROSS_NEUTRAL state=PASS v1_exact=1 v3_exact=2 refused=29 hex_refused=3 "
        b"legacy_link=0 native=0 store=0\n"
    ),
    "clean-raw-extract": (
        b"ZIP_CLEAN_RAW_V1_EXTRACT state=PASS positive=10 max_nodes=513 max_calls=2246 unknown=22 "
        b"known_refused=22 stop=21 rollback_cuts=20 max_rollback=1 preflight=27 malformed=18 "
        b"backend_memory=1 os=0 legacy=0 native=0 store=0\n"
    ),
    "clean-raw-tree": (
        b"ZIP_CLEAN_RAW_NATIVE_SHAPED_BACKEND PASS cases=16 committed=3 refused=2 abort=2 unknown=5 "
        b"publication_unknown=3 published_close_unknown=1 max_nodes=513 max_controller=1221 "
        b"max_transport=8730 exact_body_arena=1048576 rename_scope=1 direct_native=0\n"
    ),
    "clean-raw-records": (
        b"ZIP_CLEAN_RAW_WIN32_DIRECTORY_RECORDS PASS positive=5 refused=21 max_rows=66 "
        b"complete_enumeration=0 native=0\n"
    ),
}
FRESH_SIZES = (1, 92, 93, 521, 4097, 8193, 16387, 24579, 32771, 65536, 65536, 65521)
PRIOR_GEOMETRY = ((1, 65536, 103), (2, 16384, 228), (3, 16384, 207), (5, 16384, 194), (2, 24576, 564), (4, 24576, 562))


def uint(s, maximum=(1 << 64) - 1):
    need(type(s) is str and re.fullmatch(r"0|[1-9][0-9]{0,19}", s))
    n = int(s)
    need(0 <= n <= maximum)
    return n


def profile_id(raw):
    need(type(raw) is bytes and 0 < len(raw) <= 65536 and raw.isascii() and raw.endswith(b"\n") and b"\r" not in raw)
    rows = raw.decode("ascii").split("\n")[:-1]
    need(len(rows) == 8 and rows[0] == "Instrumentation level: Front-end" and rows[6] == "Binary IDs: ")
    for key, line in zip(PROFILE_LABELS, rows[1:6], strict=True):
        prefix = key + ": "
        need(line.startswith(prefix))
        uint(line[len(prefix) :])
    need(re.fullmatch(r"[0-9a-f]{40}", rows[7]) and rows[7] != "0" * 40)
    return rows[7]


def elf_identity(raw, executable):
    # ELF64 little-endian x86-64, fixed non-extended indices; mapped profile
    # sections are observed, not inferred from compiler argument strings.
    need(type(raw) is bytes and 64 <= len(raw) <= 64 * 1024 * 1024 and type(executable) is bool)
    ident, kind, machine, version, entry, phoff, shoff, flags, ehsize, phentsize, phnum, shentsize, shnum, shstrndx = (
        struct.unpack_from("<16sHHIQQQIHHHHHH", raw)
    )
    need(
        ident[:7] == b"\x7fELF\x02\x01\x01"
        and kind in ((2, 3) if executable else (1,))
        and machine == 62
        and version == 1
        and ehsize == 64
        and flags == 0
        and shentsize == 64
        and 0 < shnum <= 8192
        and 0 < shstrndx < shnum
        and 64 <= shoff <= len(raw) - shnum * 64
    )

    def section(i):
        return struct.unpack_from("<IIQQQQIIQQ", raw, shoff + i * 64)

    need(section(0) == (0,) * 10)
    names = section(shstrndx)
    need(names[1] == 3 and 0 < names[5] <= 4 * 1024 * 1024 and 0 < names[4] <= len(raw) - names[5])
    strings = raw[names[4] : names[4] + names[5]]
    need(strings.startswith(b"\0") and strings.endswith(b"\0"))
    coverage = {}
    notes = []
    for i in range(1, shnum):
        name, typ, fl, addr, off, size, link, info, align, entsize = section(i)
        need(name < len(strings) and (align == 0 or align & (align - 1) == 0))
        end = strings.find(b"\0", name)
        need(end >= name)
        label = strings[name:end]
        need(label and label.isascii())
        if typ != 8:
            need(off <= len(raw) and size <= len(raw) - off)
        if label in (b"__llvm_covmap", b"__llvm_prf_cnts"):
            need(typ in (1, 8) and size > 0 and (label != b"__llvm_covmap" or typ == 1))
            key = label.decode("ascii")
            coverage[key] = coverage.get(key, 0) + size
        if label == b".note.gnu.build-id":
            need(typ == 7 and size == 36)
            body = raw[off : off + size]
            need(struct.unpack_from("<III", body) == (4, 20, 3) and body[12:16] == b"GNU\0" and any(body[16:]))
            notes.append(body[16:].hex())
    need(set(coverage) == {"__llvm_covmap", "__llvm_prf_cnts"})
    if executable:
        need(
            phentsize == 56
            and 0 < phnum <= 128
            and 64 <= phoff <= len(raw) - phnum * 56
            and entry > 0
            and len(notes) == 1
        )
        executable_load = False
        for i in range(phnum):
            typ, fl, off, va, pa, fs, ms, align = struct.unpack_from("<IIQQQQQQ", raw, phoff + i * 56)
            need(off <= len(raw) and fs <= len(raw) - off)
            if typ == 1:
                need(fs <= ms)
                executable_load |= bool(fl & 1 and va <= entry < va + fs)
        need(executable_load)
    else:
        need(phoff == phnum == entry == 0 and not notes)
    return {
        "elf_kind": kind,
        "machine": machine,
        "coverage_sections": coverage,
        "gnu_build_id": notes[0] if notes else None,
    }


def summary_counts(summary, empty):
    need(type(summary) is dict and set(summary) == set(METRICS))
    out = {}
    for k in METRICS:
        row = summary[k]
        extra = k in ("branches", "mcdc", "regions")
        need(
            type(row) is dict
            and set(row)
            == ({"count", "covered", "percent", "notcovered"} if extra else {"count", "covered", "percent"})
        )
        n, v, p = row["count"], row["covered"], row["percent"]
        need(
            type(n) is int
            and type(v) is int
            and 0 <= v <= n < 2**63
            and type(p) in (int, float)
            and math.isfinite(p)
            and 0 <= p <= 100
            and (not empty or v == 0)
        )
        if extra:
            need(type(row["notcovered"]) is int and row["notcovered"] == n - v)
        out[k] = [n, v]
    return out


def native_summary(doc, aliases, empty):
    need(
        type(doc) is dict
        and set(doc) == {"type", "version", "data"}
        and doc["type"] == "llvm.coverage.json.export"
        and doc["version"] == "3.1.0"
        and type(doc["data"]) is list
        and len(doc["data"]) == 1
    )
    data = doc["data"][0]
    need(
        type(data) is dict
        and set(data) == {"files", "totals"}
        and type(data["files"]) is list
        and 0 < len(data["files"]) <= len(aliases)
    )
    mapped = {}
    spellings = []
    for row in data["files"]:
        need(
            type(row) is dict
            and set(row) == {"filename", "summary"}
            and type(row["filename"]) is str
            and row["filename"] in aliases
        )
        name = row["filename"]
        path = aliases[name]
        need(path not in mapped)
        mapped[path] = summary_counts(row["summary"], empty)
        spellings.append(name)
    need(spellings == sorted(spellings) and len(spellings) == len(set(spellings)))
    totals = summary_counts(data["totals"], empty)
    need(all(totals[k] == [sum(row[k][i] for row in mapped.values()) for i in (0, 1)] for k in METRICS))
    return mapped, totals


def pair_native(empty, measured):
    a, at = empty
    b, bt = measured
    need(
        set(a) == set(b)
        and all(x[k][0] == y[k][0] and x[k][1] == 0 for x, y in [(at, bt), *((a[p], b[p]) for p in a)] for k in METRICS)
    )
    return a, b


def pair_lcov(a, b, base, measured):
    need(
        len(a.raw_records) == len(b.raw_records) == 1
        and a.geometry() == b.geometry()
        and a.calls.keys() == b.calls.keys()
        and set(a.lines) == set(b.lines)
        and all(v == 0 for v in a.lines.values())
    )
    for row, summary in ((a, base), (b, measured)):
        need(
            [row.summaries["LF"], row.summaries["LH"]] == summary["lines"]
            and [row.summaries["BRF"], row.summaries["BRH"]] == summary["branches"]
        )
    return set(a.lines), {x for x, v in b.lines.items() if v > 0}


def case_marker(name, args, raw, err):
    need(
        type(raw) is bytes
        and 0 < len(raw) <= 65536
        and raw.isascii()
        and raw.endswith(b"\n")
        and b"\r" not in raw
        and err == b""
    )
    need(args == (["--neutral"] if name == "clean-raw-v3-cross" else []))
    if name in RAW_MARKERS:
        need(raw == RAW_MARKERS[name])
        return {"finite_marker": name, "records": 1}
    lines = raw.decode("ascii").split("\n")[:-1]
    number = r"(0|[1-9][0-9]{0,19})"
    sha = r"([0-9a-f]{64})"
    if name == "common-v1-fast-nomatch":
        need(len(lines) == 1)
        m = re.fullmatch(
            r"FLITZ_FAST_NOMATCH_V1_PASS fixtures=16 checks="
            + number
            + r" raw="
            + number
            + r" exact_selected="
            + number
            + r" no_match="
            + number
            + r" matched="
            + number
            + r" small="
            + number
            + r" late=1 full=32 slices=62 refused=7 wire_work=IDENTICAL corpus=NO device=NO timing=NO",
            lines[0],
        )
        need(m is not None)
        checks, raw_n, selected, no, matched, small = (uint(x) for x in m.groups())
        need(checks > 0 and 0 < selected <= raw_n and no >= 2 and matched >= 1 and no + matched + small == 16)
        return {"finite_marker": name, "records": 1, "fixtures": 16}
    need(name == "common-v1-correctness" and len(lines) == 19)
    written = []
    modes = []
    total_attempts = total_offers = 0
    for ordinal, n in enumerate(FRESH_SIZES):
        row = lines[ordinal]
        m = re.fullmatch(
            r"BLOCK_CODEC_FRESH ordinal="
            + number
            + r" logical="
            + number
            + r" written="
            + number
            + r" mode="
            + number
            + r" attempts="
            + number
            + r" offers="
            + number
            + r" phrases="
            + number
            + r" graph="
            + number
            + r"/"
            + number
            + r"/"
            + number
            + r" rank="
            + number
            + r"/"
            + number
            + r" prices=((?:[0-9]{1,10},){6}) sha="
            + sha,
            row,
        )
        need(m is not None)
        o, logical, z, mode, attempts, offers, phrases, gc, gcomp, gv, rq, rs = (uint(x) for x in m.groups()[:12])
        prices = [uint(x, (1 << 32) - 1) for x in m[13].split(",")[:-1]]
        need(
            o == ordinal
            and logical == n
            and 65 <= z <= n + 64
            and 0 <= mode <= 5
            and attempts <= 62
            and attempts & 1 == 0
            and 1 <= offers <= 63
            and offers & 1 == 1
            and (offers & ~(attempts | 1)) == 0
            and prices[0] == n + 64
            and prices[mode] == z
            and gc <= n * 256
            and gcomp <= n * 12288
            and gv <= 2147450880
            and rq <= phrases
            and rs <= 8 * phrases
        )
        minimum = (0, 92, 92, 76, 92, 76)
        need(
            all((64 + minimum[i] <= p < prices[0] if offers & (1 << i) else p == 0) for i, p in enumerate(prices) if i)
        )
        if phrases == 0:
            need(attempts == 0 and offers == 1 and rq == rs == 0 and (n > 92 or gc == gcomp == gv == 0))
        else:
            need(n > 92 and 0 < phrases < 16384 and phrases <= (n - 1) // 4)
            need(attempts == ((6) | (24 if offers & 4 else 0) | (32 if offers & 8 else 0)))
            need(all(prices[i] < prices[3 if i == 5 else 2] for i in (3, 4, 5) if offers & (1 << i)))
        need(mode == min((i for i in range(6) if offers & (1 << i)), key=lambda i: (prices[i], i)))
        written.append(z)
        modes.append(mode)
        total_attempts += attempts.bit_count()
        total_offers += (offers & 62).bit_count()
    for line, expected in zip(lines[12:18], PRIOR_GEOMETRY, strict=True):
        m = re.fullmatch(
            r"BLOCK_CODEC_PRIOR mode=" + number + r" logical=" + number + r" body=" + number + r" wire_sha=" + sha, line
        )
        need(m is not None and tuple(uint(x) for x in m.groups()[:3]) == expected)
    m = re.fullmatch(
        r"BLOCK_CODEC_V1_DIRECTED_PASS fresh=12 logical=283327 raw=284095 selected="
        + number
        + r" raw_selected="
        + number
        + r" compressed="
        + number
        + r" attempts="
        + number
        + r" offers="
        + number
        + r" prior=6 full=19 slices=37 refusals="
        + number
        + r" checks="
        + number
        + r" named_encode=21141308 named_decode=10131260 modes=((?:[0-9]{1,2},){6}) repeat=YES cold=YES",
        lines[-1],
    )
    need(m is not None)
    selected, raw_n, compressed, attempts, offers, refusals, checks = (uint(x) for x in m.groups()[:7])
    mode_counts = [uint(x, 12) for x in m[8].split(",")[:-1]]
    need(
        selected == sum(written)
        and raw_n == modes.count(0)
        and compressed == 12 - raw_n
        and raw_n > 0
        and compressed > 0
        and attempts == total_attempts
        and offers == total_offers
        and refusals > 0
        and checks > 0
        and mode_counts == [modes.count(i) for i in range(6)]
    )
    return {"finite_marker": name, "records": 19, "fixtures": 12, "prior": 6}


def event_identity(environ):
    # Only the disposable standard public GitHub-hosted main qualification job.
    need(
        environ.get("GITHUB_ACTIONS") == "true"
        and environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and environ.get("GITHUB_REPOSITORY") == REPO
        and environ.get("GITHUB_REPOSITORY_ID") == "1269047288"
        and environ.get("GITHUB_REPOSITORY_OWNER_ID") == "28989754"
        and environ.get("GITHUB_REF") == "refs/heads/main"
        and environ.get("GITHUB_JOB") == "qualify"
    )
    head = environ.get("GITHUB_SHA")
    event = environ.get("GITHUB_EVENT_NAME")
    manual = environ.get("FLITZ_QUALIFICATION_EXPECTED_COMMIT", "")
    need(type(head) is str and re.fullmatch(r"[0-9a-f]{40}", head) and environ.get("GITHUB_WORKFLOW_SHA") == head)
    need(
        (event == "push" and manual == "")
        or (
            event == "workflow_dispatch"
            and type(manual) is str
            and re.fullmatch(r"[0-9a-f]{40}", manual)
            and manual == head
        )
    )
    runid = uint(environ.get("GITHUB_RUN_ID"))
    attempt = uint(environ.get("GITHUB_RUN_ATTEMPT"))
    need(runid > 0 and attempt == 1)
    return head, {"event": event, "id": str(runid), "attempt": attempt, "job": "qualify"}


def strong_source_roster(raw):
    # The reviewed launcher owns this exact canonical three-body strong roster.
    # It is not a user/dispatch input or arbitrary path list; the event's own
    # workflow is independently joined by native identity and exact literal.
    need(type(raw) is str and raw.isascii() and 0 < len(raw) <= 1024)

    def pairs(items):
        result = {}
        for name, value in items:
            need(name not in result)
            result[name] = value
        return result

    roster = json.loads(raw, object_pairs_hook=pairs)
    need(type(roster) is dict and list(roster) == QUALIFICATION_PATHS[1:] and wire(roster)[:-1] == raw.encode("ascii"))
    for value in roster.values():
        need(
            type(value) is list
            and len(value) == 2
            and type(value[0]) is int
            and 0 < value[0] <= 1024 * 1024
            and type(value[1]) is str
            and re.fullmatch(r"[0-9a-f]{64}", value[1])
        )
    return roster


def current_qualification_sources(gitout, root, strong_raw):
    # Exact immutable HEAD and index rows must agree before reading any body.
    strong = strong_source_roster(strong_raw)
    raw = gitout("ls-files", "--stage", "-z", "--", *QUALIFICATION_AUTHORITY_PATHS)
    tree = gitout("ls-tree", "-z", "HEAD", "--", *QUALIFICATION_AUTHORITY_PATHS)
    need(raw.endswith(b"\0") and tree.endswith(b"\0"))
    index_rows = {}
    tree_rows = {}
    for blob, rows, expected_type in ((raw, index_rows, "0"), (tree, tree_rows, "blob")):
        for item in blob[:-1].split(b"\0"):
            fields, path_raw = item.split(b"\t", 1)
            first, second, third = fields.decode("ascii").split(" ")
            path = path_raw.decode("ascii")
            mode, native, kind = (first, second, third) if expected_type == "0" else (first, third, second)
            need(
                path in QUALIFICATION_AUTHORITY_PATHS
                and path not in rows
                and mode == "100644"
                and kind == expected_type
                and re.fullmatch(r"[0-9a-f]{40}", native)
            )
            rows[path] = native
    need(list(index_rows) == list(tree_rows) == QUALIFICATION_AUTHORITY_PATHS and index_rows == tree_rows)
    out = {}
    for path in QUALIFICATION_PATHS:
        raw_body = held_bytes(root / path, 1024 * 1024)
        actual = pin4(raw_body)
        need(actual[2] == tree_rows[path])
        if path == QUALIFICATION_PATHS[0]:
            # Workflow cannot self-pin its strong hash: this joins its exact
            # immutable event-native identity and the independent literal, not
            # an external assertion of the workflow's own SHA256.
            line = ("      FLITZ_QUALIFICATION_STRONG_PINS: '" + strong_raw + "'").encode("ascii")
            need(raw_body.splitlines().count(line) == 1)
        else:
            need(actual[:2] == strong[path])
        out[path] = actual
    return {
        "body": out,
        "context_native": {path: {"mode": "100644", "git": tree_rows[path]} for path in CONTEXT_ONLY_PATHS},
    }


def observe_profile_identity(names, root, env, td, p, label, binary_id):
    so, se, cap = run([names["profdata"], "show", "--binary-ids", str(p)], root, env, td, label, 120, 65536)
    need(se == b"" and profile_id(so) == binary_id)
    return cap


def observe_native_summary(names, root, env, td, exe, aliases, prod, label, extra):
    so, se, capture = run(
        [
            names["cov"],
            "export",
            "-format=text",
            "-summary-only",
            "-num-threads=1",
            "-debuginfod=false",
            *extra,
            str(exe),
        ],
        root,
        env,
        td,
        label,
        180,
        16 * 1024 * 1024,
    )
    need(se == b"")
    parsed = native_summary(prod.decode(so), aliases, label.startswith("empty"))
    return parsed, capture


def observe_lcov(names, root, env, td, exe, paths, inventory, val, label, extra):
    so, se, capture = run(
        [
            names["cov"],
            "export",
            "-format=lcov",
            "-num-threads=1",
            "-debuginfod=false",
            *extra,
            str(exe),
            "-sources",
            *[str(root / x) for x in paths],
        ],
        root,
        env,
        td,
        label,
        180,
        64 * 1024 * 1024,
    )
    need(se == b"")
    raw = normalize(so, root, paths)
    scope = {
        "compiled_sources": paths,
        "source_files": [inventory[x] for x in paths],
        "compiler": {"id": "clang"},
    }
    reports, count = val.parse_lcov(raw, scope, label.startswith("empty"))
    need(count == len(paths) and set(reports) == set(paths))
    return raw, reports, capture


def main():
    global ACTIVE, MUTATION
    need(
        type(EXPECTED_PARENT) is str
        and re.fullmatch(r"[0-9a-f]{40}", EXPECTED_PARENT)
        and type(EXPECTED_CHANGED) is list
        and EXPECTED_CHANGED == EXPECTED_CHANGED_PATHS
    )
    need(
        sys.platform == "linux"
        and sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1
        and sys.flags.optimize == 0
    )
    head, run_identity = event_identity(os.environ)
    strong_raw = os.environ.get("FLITZ_QUALIFICATION_STRONG_PINS")
    strong_source_roster(strong_raw)
    root = Path(os.environ["GITHUB_WORKSPACE"]).resolve(strict=True)
    temp = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    need(
        root != temp
        and not temp.is_relative_to(root)
        and Path(__file__).resolve(strict=True) == root / QUALIFICATION_PATHS[1]
    )
    # Pass only the fixed stock command environment; no inherited API tokens,
    # profiling switches, build flags, loader overrides or artifact credentials.
    need(os.environ.get("PATH") == "/usr/bin:/bin")
    env = {
        "PATH": "/usr/bin:/bin",
        "HOME": str(temp),
        "LANG": "C.UTF-8",
        "LC_ALL": "C.UTF-8",
        "DEBUGINFOD_URLS": "",
        "GITHUB_SHA": head,
        "FLITZ_COVERAGE_HEAD": head,
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_CONFIG_SYSTEM": "/dev/null",
        "GIT_OPTIONAL_LOCKS": "0",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
    }
    # The donor module is exact current source before importing; no external provider/tool install.
    for path, expected in EXACT_DONOR_PIN4.items():
        q = root / path
        regular(q, 16 * 1024 * 1024)
        need(pin4(q.read_bytes()) == expected)
    sys.path.insert(0, str(root / "tools/ci"))
    import flitz_coverage_produce as prod
    import flitz_coverage_validate as val

    need(
        Path(prod.__file__) == root / "tools/ci/flitz_coverage_produce.py"
        and Path(val.__file__) == root / "tools/ci/flitz_coverage_validate.py"
    )
    git = prod.tool("git")

    def gitout(*args):
        return prod.command_capture([git, *args], root, env, max_bytes=16 * 1024 * 1024)

    need(
        gitout("rev-parse", "HEAD").decode().strip() == head
        and gitout("rev-parse", "HEAD^").decode().strip() == EXPECTED_PARENT
    )
    tree_id = gitout("rev-parse", "HEAD^{tree}").decode("ascii").strip()
    need(re.fullmatch(r"[0-9a-f]{40}", tree_id))
    qualification_sources = current_qualification_sources(gitout, root, strong_raw)
    changed = gitout("diff-tree", "--no-commit-id", "--name-only", "-r", "-z", EXPECTED_PARENT, head)
    need(
        changed.endswith(b"\0")
        and sorted(x.decode("utf-8", "strict") for x in changed[:-1].split(b"\0")) == EXPECTED_CHANGED
    )
    raw = prod.tracked_config(root, "tools/ci/flitz_coverage_config.json", env)
    need(pin4(raw) == CONFIG_PIN4)
    cfg, config_pin = prod.config_read(root / "tools/ci/flitz_coverage_config.json", raw)
    h, inventory = prod.source_inventory(root, cfg, env)
    need(h == head)
    for path, row in EXACT_SOURCE.items():
        v = inventory[path]
        need(
            v["git"] == row["pin4"][2]
            and v["native_sha256"] == row["pin4"][1]
            and v["native_bytes"] == row["pin4"][0]
            and v["class"] == row["class"]
        )
    selected = []
    for lane in ("linux-clean-raw-extract", "linux-common-v1"):
        opt = cfg["native_lanes"][lane]
        need(
            opt["enabled"] is False
            and opt["kind"] == "direct"
            and opt["compiler"] == "clang"
            and opt["llvm_version"] == "22.1.2"
        )
        selected.extend((lane, t) for t in opt["direct_targets"])
    need(selected == [(r["lane"], r["target"]) for r in EXACT_TARGETS])
    ACTIVE = True
    names, versions = prod.stock_preflight(cfg["native_lanes"]["linux-clean-raw-extract"], root, env)
    need(prod.stock_preflight(cfg["native_lanes"]["linux-common-v1"], root, env) == (names, versions))
    ACTIVE = False
    capacity(temp)
    MUTATION = True
    result_dir = temp / "flitz-disabled-seven-direct-qualification-result"
    need(not result_dir.exists())
    work = Path(tempfile.mkdtemp(prefix="flitz-disabled-direct-seven-qualification-", dir=temp))
    results = []
    source_union = {}
    all_binary_ids = set()
    for entry in EXACT_TARGETS:
        target = entry["target"]
        name = target["name"]
        td = work / name
        td.mkdir()
        obj = []
        deps = set()
        units = []
        for i, (unit, allowed) in enumerate(zip(target["sources"], entry["unit_closures"], strict=True)):
            src = prod.inside(root, unit["path"])
            o = td / f"tu{i}.o"
            dep = td / f"tu{i}.d"
            is_c = src.suffix == ".c"
            cmd = [
                names["cc" if is_c else "cxx"],
                "-std=c17" if is_c else "-std=c++20",
                "-O1",
                "-fno-lto",
                "-fprofile-instr-generate",
                "-fcoverage-mapping",
                *unit["flags"],
                *["-I" + str(root if p == "." else prod.inside(root, p)) for p in unit["includes"]],
                *["-D" + x for x in unit["defines"]],
                "-MMD",
                "-MF",
                str(dep),
                "-c",
                str(src),
                "-o",
                str(o),
            ]
            _, _, capture = run(cmd, root, env, td, f"compile{i}", 300)
            body = held_bytes(o, 64 * 1024 * 1024)
            op = pin4(body)
            elf = elf_identity(body, False)
            del body
            md = pin4(held_bytes(dep, 1024 * 1024))
            actual = sorted(set(prod.direct_closure(dep, root, inventory)))
            need(
                unit["path"] in actual
                and set(actual) <= set(allowed)
                and all(x in EXACT_SOURCE for x in actual)
                and pin4(held_bytes(dep, 1024 * 1024)) == md
            )
            deps.update(actual)
            obj.append(str(o))
            units.append(
                {
                    "path": unit["path"],
                    "dependencies": actual,
                    "object_pin4": op,
                    "elf": elf,
                    "mmd_pin4": md,
                    "compile": capture,
                }
            )
        exe = td / "test"
        _, _, link_capture = run(
            [
                names["cxx"],
                "-fprofile-instr-generate",
                "-fno-lto",
                "-Wl,--build-id=sha1",
                *target["link_flags"],
                *obj,
                "-o",
                str(exe),
            ],
            root,
            env,
            td,
            "link",
            300,
        )
        body = held_bytes(exe, 64 * 1024 * 1024)
        exe_pin = pin4(body)
        exe_elf = elf_identity(body, True)
        del body
        binary_id = exe_elf["gnu_build_id"]
        need(binary_id not in all_binary_ids)
        all_binary_ids.add(binary_id)
        for i, row in enumerate(units):
            need(
                pin4(held_bytes(td / f"tu{i}.o", 64 * 1024 * 1024)) == row["object_pin4"]
                and pin4(held_bytes(td / f"tu{i}.d", 1024 * 1024)) == row["mmd_pin4"]
            )
        profdir = td / "profiles"
        profdir.mkdir()
        testenv = dict(env, LLVM_PROFILE_FILE=str(profdir / "%b-%m-%p.profraw"))
        cases = []
        for i, args in enumerate(target["arguments"]):
            so, se, capture = run([str(exe), *args], root, testenv, td, f"case{i}", 120)
            marker = case_marker(name, args, so, se)
            cases.append({"argument_index": i, "arguments": args, "capture": capture, "marker": marker})
        raws = sorted(profdir.iterdir())
        need(
            len(raws) == len(target["arguments"])
            and 0 < len(raws) <= 64
            and all(re.fullmatch(binary_id + r"-[A-Za-z0-9_-]+\.profraw", x.name) for x in raws)
        )
        pins = [pin4(held_bytes(x, 64 * 1024 * 1024)) for x in raws]
        need(sum(x[0] for x in pins) <= 128 * 1024 * 1024)

        raw_evidence = [
            {
                "pin4": p,
                "binary_id": binary_id,
                "show": observe_profile_identity(names, root, env, td, x, f"show-raw{i}", binary_id),
            }
            for i, (x, p) in enumerate(zip(raws, pins, strict=True))
        ]
        merged = td / "merged.profdata"
        _, se, merge_capture = run(
            [
                names["profdata"],
                "merge",
                "-num-threads=1",
                "-failure-mode=any",
                *[str(x) for x in raws],
                "-o",
                str(merged),
            ],
            root,
            env,
            td,
            "merge",
            180,
        )
        need(se == b"")
        merged_pin = pin4(held_bytes(merged, 64 * 1024 * 1024))
        merged_evidence = observe_profile_identity(names, root, env, td, merged, "show-merged", binary_id)
        # Full native summary without restrictive -sources first; no empty-list export fallback.
        aliases = {str(root / x): x for x in deps}
        need(len(aliases) == len(deps))

        e, ec = observe_native_summary(names, root, env, td, exe, aliases, prod, "empty-native", ["-empty-profile"])
        m, mc = observe_native_summary(
            names,
            root,
            env,
            td,
            exe,
            aliases,
            prod,
            "measured-native",
            ["-instr-profile=" + str(merged), "-check-binary-ids"],
        )
        empty, measured = pair_native(e, m)
        paths = sorted(x for x in empty if inventory[x]["class"] == "maintained")
        need(
            paths
            and all(
                inventory[x]["class"] in ("maintained", "test") and inventory[x]["language"] == "native" for x in empty
            )
        )

        er, em, el = observe_lcov(names, root, env, td, exe, paths, inventory, val, "empty-lcov", ["-empty-profile"])
        mr, mm, ml = observe_lcov(
            names,
            root,
            env,
            td,
            exe,
            paths,
            inventory,
            val,
            "measured-lcov",
            ["-instr-profile=" + str(merged), "-check-binary-ids"],
        )
        rows = []
        for path in paths:
            base, hits = pair_lcov(em[path], mm[path], empty[path], measured[path])
            u = source_union.setdefault(path, [set(), set()])
            u[0].update(base)
            u[1].update(hits)
            rows.append(
                {"path": path, "native": EXACT_SOURCE[path]["pin4"][2], "lines": sorted(base), "hit": sorted(hits)}
            )
        need(
            pin4(held_bytes(exe, 64 * 1024 * 1024)) == exe_pin
            and [pin4(held_bytes(x, 64 * 1024 * 1024)) for x in raws] == pins
            and pin4(held_bytes(merged, 64 * 1024 * 1024)) == merged_pin
        )
        for i, row in enumerate(units):
            need(
                pin4(held_bytes(td / f"tu{i}.o", 64 * 1024 * 1024)) == row["object_pin4"]
                and pin4(held_bytes(td / f"tu{i}.d", 1024 * 1024)) == row["mmd_pin4"]
            )
        results.append(
            {
                "target": name,
                "lane": entry["lane"],
                "units": units,
                "exe_pin4": exe_pin,
                "exe_elf": exe_elf,
                "link": link_capture,
                "cases": cases,
                "raw_profiles": raw_evidence,
                "merge": merge_capture,
                "merged": {"pin4": merged_pin, "binary_id": binary_id, "show": merged_evidence},
                "native_empty": empty,
                "native_measured": measured,
                "native_totals": [e[1], m[1]],
                "native_summary_captures": [ec, mc],
                "compiled_not_mapped": sorted(deps - set(empty)),
                "mapped_test_paths": sorted(set(empty) - set(paths)),
                "paired_lcov_pin4": [pin4(er), pin4(mr)],
                "lcov_captures": [el, ml],
                "unique_source_line_rows": rows,
            }
        )
    ah, after = prod.source_inventory(root, cfg, env)
    need(
        ah == head
        and after == inventory
        and len(results) == len(all_binary_ids) == 7
        and [r["target"] for r in results] == [r["target"]["name"] for r in EXACT_TARGETS]
    )
    ACTIVE = True
    need(prod.stock_preflight(cfg["native_lanes"]["linux-clean-raw-extract"], root, env) == (names, versions))
    ACTIVE = False
    need(
        prod.tracked_config(root, "tools/ci/flitz_coverage_config.json", env) == raw
        and gitout("rev-parse", "HEAD").decode("ascii").strip() == head
        and gitout("rev-parse", "HEAD^{tree}").decode("ascii").strip() == tree_id
        and current_qualification_sources(gitout, root, strong_raw) == qualification_sources
    )
    rows = [
        {"path": path, "native": EXACT_SOURCE[path]["pin4"][2], "lines": sorted(v[0]), "hit": sorted(v[1])}
        for path, v in sorted(source_union.items())
    ]
    receipt = {
        "schema": "flitz-ZIP-disabled-seven-direct-qualification-v2",
        "state": "PASS",
        "head": head,
        "tree": tree_id,
        "parent": EXPECTED_PARENT,
        "run": run_identity,
        "qualification_sources": qualification_sources,
        "exact_changed_paths": EXPECTED_CHANGED_PATHS,
        "python": {"implementation": sys.implementation.name, "version": list(sys.version_info[:3])},
        "configuration_sha256": config_pin,
        "configuration_pin4": CONFIG_PIN4,
        "stock": versions,
        "provider": False,
        "native_whole_project_coverage": False,
        "complete_seven_targets": True,
        "variant": "linux-x86-64-clang-22.1.2-O1-source-coverage",
        "targets": results,
        "union_rows": rows,
        "mapped_lines": sum(len(x["lines"]) for x in rows),
        "actual_hits": sum(len(x["hit"]) for x in rows),
        "unmapped_candidate_paths": sorted(set(EXACT_SOURCE) - {x for r in results for x in r["native_empty"]}),
    }
    raw_result = wire(receipt)
    need(0 < len(raw_result) <= 16 * 1024 * 1024)
    # Only this bounded source/line/receipt metadata is eligible for an exact
    # artifact action. No binary, raw profile, raw exporter or credentials.
    ACTIVE = True
    result_dir.mkdir(mode=0o700)
    need(result_dir.resolve(strict=True) == result_dir and not list(result_dir.iterdir()))
    owned_file(result_dir / "qualification.json", raw_result)
    ACTIVE = True
    need(
        [p.name for p in result_dir.iterdir()] == ["qualification.json"]
        and held_bytes(result_dir / "qualification.json", 16 * 1024 * 1024) == raw_result
    )
    ACTIVE = False
    print(
        "ZIP_DISABLED_SEVEN_DIRECT_QUALIFICATION PASS "
        + str(len(raw_result))
        + " "
        + digest(raw_result)
        + " targets=7 complete=YES provider=NO",
        flush=True,
    )
    return 0


if __name__ == "__main__":
    try:
        rc = main()
    except BaseException:
        print(
            "ZIP_DISABLED_SEVEN_DIRECT_QUALIFICATION UNKNOWN no_successor=YES"
            if ACTIVE
            else "ZIP_DISABLED_SEVEN_DIRECT_QUALIFICATION HOLD no_successor=YES",
            flush=True,
        )
        rc = 79 if ACTIVE else 78
    raise SystemExit(rc) from None
