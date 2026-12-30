"""Original protected common Store preflight host route, source-only candidate.

The existing qualified native Git stock observer is used for read-only native
metadata, never a scanner or a product/package/installation operation.
Only a separate owner-reviewed exact workflow may invoke this actor.
"""

from __future__ import annotations

import _imp
import _strptime
import binascii
import calendar
import collections
import contextlib
import copy
import dataclasses
import datetime
import difflib
import encodings.cp437
import enum
import errno
import fcntl
import hashlib
import importlib
import importlib.machinery
import io
import json
import linecache
import locale
import os
import pathlib
import re
import resource
import signal
import stat
import struct
import subprocess
import sys
import tokenize
import traceback
import types
import typing
import unittest
import zipfile
import zipimport
import zlib

WORKFLOW = ".github/workflows/flitz-store-preflight.yml"
ACTOR = "tools/ci/flitz_store_preflight_hosted.py"
HOST_TEST = "tools/ci/test_flitz_store_preflight_hosted.py"
IMAGE = "20261129.29.1"
GIT_VERSION = "2.56.1"
SCHEDULE = "17 2 * * *"
MIB = 1024**2
REPOS = {"strmt7/FlitzZip": ("sha1", 40), "strmt7/FlitzFS": ("sha1", 40), "strmt7/FlitzRAM": ("sha256", 64)}
FIELDS = (
    "GITHUB_REPOSITORY",
    "GITHUB_REPOSITORY_OWNER",
    "GITHUB_REF",
    "GITHUB_REF_TYPE",
    "GITHUB_SERVER_URL",
    "GITHUB_SHA",
    "GITHUB_WORKFLOW_SHA",
    "GITHUB_WORKFLOW_REF",
    "GITHUB_RUN_ID",
    "GITHUB_RUN_ATTEMPT",
    "RUNNER_ENVIRONMENT",
    "RUNNER_OS",
    "RUNNER_ARCH",
    "ImageVersion",
    "GITHUB_EVENT_NAME",
    "FLITZ_EXPECTED_HEAD",
)
SHARED = tuple(
    sorted(
        (
            "flitz_private_store_evidence.py",
            "test_flitz_private_store_evidence.py",
            "flitz_store_audit_matrix.json",
            "flitz_store_audit_contract.py",
            "flitz_store_audit_policy.py",
            "flitz_store_audit_security.py",
            "test_flitz_store_audit_policy.py",
            "test_flitz_store_audit_security.py",
            "flitz_store_ui_selector.py",
            "test_flitz_store_ui_selector.py",
            "flitz_configured_route_adapter.py",
            "test_flitz_configured_route_adapter.py",
            "flitz_security_route.py",
            "test_flitz_security_route.py",
            "flitz_security_event_route.py",
            "test_flitz_security_event_route.py",
            "flitz_security_current_receipt.py",
            "test_flitz_security_current_receipt.py",
        )
    )
)
SUPPORT = (
    "flitz_security_coverage.py",
    "flitz_native_coverage_hosted.py",
    "flitz_store_preflight_native_route.py",
    "test_flitz_store_preflight_native_route.py",
    "flitz_store_preflight.py",
    "test_flitz_store_preflight.py",
    "flitz_clean_shipping_closure.py",
    "test_flitz_clean_shipping_closure.py",
)
COMMERCE_SOURCE_ROLES = (
    "include/flitz/commerce/store_entitlement_adapter_r0.hpp",
    "include/flitz/commerce/store_entitlement_gate.hpp",
    "tests/commerce/CMakeLists.txt",
    "tests/commerce/README.md",
    "tests/store_entitlement_adapter_r0_tests.cpp",
)
SHIPPING_REVIEWED = json.loads(r"""{
  "strmt7/FlitzFS": {
    ".gitattributes": [
      17275,
      "5753fed0fce902d2f3b46b06a9dc8ad4623372f7d030e100424988bee74bf367",
      "9f7fcb9a90a943ce93ee7efe3d58e2f471568875",
      "ca011ee2be708644c761d528af561babdb9f1610bd7c038a87dabe6f6776486e"
    ],
    "LICENSE": [
      2413,
      "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
      "129ec85614fa8c7303afb4bf4cd14c599a160091",
      "99997b40fdb0003cc77f75994e3e4c199ff9a35e37bc7c13a573d8b93f7ebdda"
    ],
    "LICENSES/AGPL-3.0.txt": [
      34523,
      "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
      "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
      "f411c2535762f7fd99c56d45b0942ddc78395144f5f47ea9ddd78814093fb966"
    ],
    "LICENSES/Flitz-Noncommercial-1.0.txt": [
      5540,
      "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
      "7dafd828d1f94866e424e72f33587d9e8c20cb66",
      "243d5c5e28f2e95678596d21cfaf97e1ad1f3815f7e75ee7257f690869b1336a"
    ],
    "LICENSING.md": [
      158272,
      "bae9bbf23744ec2c58ab34559acecf93119053724cef0250941be3d34fc22bae",
      "e27e91e15df2bbd19b5f927d5c79d396609aa4b6",
      "b74fb0e1a6f94d7b82d7e52805f4ec5168f474112172678051ddbd533fd69b40"
    ],
    "clean_product/CMakeLists.txt": [
      13628,
      "fbe2cbc82d4c2df6cf941c153d67b2f24ce01566e424137a539c7f86189e4cb1",
      "48c5503a9a2a4b8087622418e736bb4c6c6f71c7",
      "784bb4108d2767a799d836eff8f42de774e07d873d7727f0c1d140b85153e8c6"
    ],
    "clean_product/windows_file_cli.cpp": [
      42843,
      "d8fe86baa54758ef9700127e8396d1b9687769ce25a685dbe1d146d28915d434",
      "b2ec142575002c5f7e4b9283533b8fbcd06a95b2",
      "3d405a89b2a85c10bf39b92e26396fd1079e1209ce0f70a263bd63354a228bd8"
    ],
    "docs/DEPENDENCY_AUDIT.md": [
      15117,
      "a50508c644b34b51a76f44d347405bf276be97d1e60fb2cb1e99e8a046191ee7",
      "efa3b8f6343ad4a6201130700d032362b0175da4",
      "59c45b50c75fb9e16ac8318600c2682aa8e5135207c1c602ca193f48e24db168"
    ],
    "src/clean_file_core.cpp": [
      1057,
      "1e837785296378a35e92f86f35d24890ef6f3a033fe0f5f208ef041c009db96c",
      "a792d99f678715ec6ad78012d38d26b4f86a8bcd",
      "ee38d8d58869dfe616815a621911eb8560b66859b1c0996027b3e1f218a39882"
    ],
    "src/clean_file_core.hpp": [
      1398,
      "2878eb8730e6ebc666c2ce5c8d722cf26597e0d119773ab64e1d2271c004849d",
      "1d4184f693e4d883a12ce6d77e4c995c3ee699ad",
      "2a7dbdcb9234b4d51d61c91460bbc9e94603a5de6e4c80a23ebab9a8dfb0ecfd"
    ],
    "src/clean_generation.hpp": [
      19670,
      "5be41c2d3a12b5da87502998be1091bfc99a6d90b0e157696467e2df0da120b6",
      "5e71251a6ba5e3928dee4bd1fbec582e8e91f514",
      "9f621baf59b466a2906a5ca02613a799efab422f643bcc98dff13fa7072d48bc"
    ],
    "src/clean_generation_recovery.hpp": [
      8254,
      "07e6e4fdc789732be66930cb22de979fd30a4e2acf37938e9c2a8fa42e0e728d",
      "28cc3ff73f1e021f963ebf8ae680043ec9a75c9f",
      "373ec2497e60435f3f88c7ef0903e4cbf29137cf283c34c62b096d77c1e6cd88"
    ],
    "src/framed_prefix_block_research.hpp": [
      10403,
      "e42cc1798da4b57ba661be7eaf43aa805c3cfcccec2fac1759f11d73c6a9a382",
      "6c5da94dbe06444e6dfb189c1006cddf29638dcd",
      "3b94e4b0cf7da392382a8f978c6ef81b951a86aa4649a6a9f9c68a70d3788684"
    ],
    "tools/ci/flitz_license_provenance.py": [
      25352,
      "37fb8c8e299e232d490df8adaaf0d679ac346088f4e73f4286426eafcba70377",
      "b333af2bdb6a4f6207a1e821aaaff9a8bb1adf02",
      "e7e32ed1be21159e0854fa18739209c0ce74d1164342206ab7402159ad71d4bc"
    ]
  },
  "strmt7/FlitzZip": {
    ".gitattributes": [
      13248,
      "1fccb31695cf8900bd6c72927a19e09dd1cf05e726cc0c160a714a604f2e0466",
      "44faeb372e0eaa4f4080bfceeef02e96017208fb",
      "52da05b3d282f4e2a818743b976a3b168ac9543df8620cca01e66285997d940c"
    ],
    "LICENSE": [
      2413,
      "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
      "129ec85614fa8c7303afb4bf4cd14c599a160091",
      "99997b40fdb0003cc77f75994e3e4c199ff9a35e37bc7c13a573d8b93f7ebdda"
    ],
    "LICENSES/AGPL-3.0-historical-root.txt": [
      34495,
      "30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237",
      "7d84c29129c775713b228afaeba677cba5becfd1",
      "73e9aa1c4882c0a73660b574e019c00eaaeaa1876506e5d95136fe2d3554aee5"
    ],
    "LICENSES/AGPL-3.0.txt": [
      34523,
      "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
      "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
      "f411c2535762f7fd99c56d45b0942ddc78395144f5f47ea9ddd78814093fb966"
    ],
    "LICENSES/Flitz-Noncommercial-1.0.txt": [
      5540,
      "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
      "7dafd828d1f94866e424e72f33587d9e8c20cb66",
      "243d5c5e28f2e95678596d21cfaf97e1ad1f3815f7e75ee7257f690869b1336a"
    ],
    "LICENSING.md": [
      250307,
      "38c99f663ef0aee97913f870b2efc837d6c1dc514435ba9f0fd6df74a944bf3e",
      "52ade130e6002364c86a47970f44080df78eba84",
      "8dfbff9ad45b17954c1bbf7df33047035b8a993355d845490591b39670cb36c1"
    ],
    "clean_product/CMakeLists.txt": [
      5179,
      "f12a0999c8b2129234395265881a22821e6a28f7def434e97f3ec6b8fa104139",
      "16b8ec3261b4e8a1011eafa48e5ea6c67b926d98",
      "fb9578de54bca74f154ded8241fea40b1fb52918ed49430f46070883a85d280f"
    ],
    "clean_product/flzip_raw_core.cpp": [
      5691,
      "75d6cca6777df646063ff74ce5dc1896236798827db46c2c520bf037aa1191dd",
      "aa592ac9b97c87a14cbfbaadf320754e9e5e3f1f",
      "5a60824a13424622ebdc16926cee29391b63486287507054da5e768b6461e8b2"
    ],
    "clean_product/flzip_raw_core.hpp": [
      1251,
      "92bb57438f81040e003359f8645c2451e0b4038f2b9c6d63ea17ad18bf547710",
      "a6ce34a8f29921b6e1506dec00dd4b3f35176100",
      "8ed944dddd4124338db37c7f271c1eadbc904ba9ad0ee86b737b256242e2b039"
    ],
    "clean_product/flzip_raw_extract.cpp": [
      2073,
      "249f7a95501837711020050d5a8b84667e6a9bdea6c6794b56c78f3a246d8841",
      "7c60cf238a931f375cde5dd718f8844e93f942fc",
      "b566572ee2c6b6900d9ddf3cff43f81b0ac6c0d2907e43bd417e657cf538ce3a"
    ],
    "clean_product/flzip_raw_extract.hpp": [
      6808,
      "9d9e00410aaea326a14f17b4216883da87ea42c3d351d6d595b66555c4b9fe22",
      "339a23e509d300ebdc9db33aa27b67ca930ac720",
      "aea6fc9e910b9e54a8971eabd47f3e5102a0000dc81468654b69c5aa82b96fa4"
    ],
    "clean_product/flzip_raw_extract_controller.hpp": [
      16608,
      "390c6b427771116163eba67d14eae21a7d7a9c45d395661e427610bb7ad8a872",
      "61216f65ee364e382a14af51b48adc7575fa5a81",
      "4fd7275713e1c882c05851d5de602b2dc0cc3ee58c45d534e57b87ef52cbba40"
    ],
    "clean_product/flzip_raw_multi.cpp": [
      15362,
      "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
      "246d2652aab1e5f1a209ce678f647595d4a6f3e8",
      "9d557de3b6bf542e33844526a5610e513a2976e7a23a1875ff621774e0d7633c"
    ],
    "clean_product/flzip_raw_multi.hpp": [
      2451,
      "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
      "a084e48f5dace8510504e98f32ebc8ebde205bac",
      "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7"
    ],
    "clean_product_create/CMakeLists.txt": [
      4191,
      "8db099353f6c68b4d5be2d073930b72c4bbedfed284e5b1dc9827fe2fea99f42",
      "39bd6beacc4ab1cdb8d520e5d2a3173029ea8361",
      "2b2bd5be3eadaa19010184f976821b35804588ecf30e114c9cd922e6ef97bd08"
    ],
    "clean_product_create/flzip_raw_create.cpp": [
      2195,
      "f758e1873c906c23d2cfef1180876f7e90e9a60ad3cde0bb3fc6eccf0e1d91cd",
      "44b6a647e5f5d4cb1dc066c627769e2180c5c91e",
      "a92ec03b0d352131e691536b107584e678d7c0704ab2d5fd2baed6f53d27f567"
    ],
    "clean_product_create/flzip_raw_create.hpp": [
      8078,
      "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3",
      "017421fae232ea366bf83e86622f02f91c54fdae",
      "9e986a0106e4729d9f06e8ffffadce984f6bb0217ca93e7c9feab489a96048bc"
    ],
    "clean_product_create/flzip_raw_create_controller.hpp": [
      20703,
      "951ce679e74d1311b5c12d0e136ade23a825b9dc8d77d63f45f7d53f98bcf6d8",
      "d64deca6bf7e5a16d276f685e268c0e352ca177e",
      "3b2c00088031930b3bd3891f98573ac2fb85b532f79bcf1141d2bef49e2e050e"
    ],
    "docs/third-party.md": [
      16215,
      "f2420942b666e9db73ce526b377817ed3f4efa7565e42a01c288176d97d79494",
      "479104c3e7ee84fcd0c90897d84d5da4af0d683b",
      "91d05415151a9d63b9027952aeafc2489153a2f48a793214939969ad216de0c5"
    ],
    "resources/licenses/license-notices.json": [
      2175,
      "e781cd4afc470dc762c6db22b99d2299e49944c1bd5cd2a712cf472f53e3de4b",
      "56e729eefdc2e525fdcbc615154f66e520bfc6a2",
      "bd42ce9a87f0db125e8c2086f8959305fea1fb399a66a6cf668c68fcdffc72f0"
    ],
    "resources/licenses/store-candidate-license-notices.json": [
      1646,
      "d177dabd48d5bc2c8bc23aaf778f3f5ff06361732962508a73c2aa74323ad443",
      "fe6863086470c772f93a50f602f6fee2d5a86f6c",
      "f47670efa28f570c7809e27f55c7435021a859997bfad550a63bf334053b65f6"
    ],
    "resources/store/original-store-candidate-payload-plan.json": [
      3477,
      "48c09034a999ceb5fad0ea4967019a2c29320a5e87b6e5bdf43e47496e3ca57e",
      "0f025643f449b2f3994930a32009fbf993c4fff2",
      "8ab44e5845fbbd59f77c28bc26e8ca3bc6273fb77080a37075db1697ae4296f3"
    ],
    "resources/store/original-store-classic-candidate-payload-plan.json": [
      4278,
      "add30d39faf28eca15e77fbdf174f217a2d5d0cb9cfd4fe87137b51f33ed287f",
      "a70240f42a6c1dc4d2935565cde8104f74cad41a",
      "1f9831f6cdf8017a8d43fde1325a71f36af95539f9d4b77874f1923461596620"
    ],
    "tools/ci/flitz_license_provenance.py": [
      25352,
      "37fb8c8e299e232d490df8adaaf0d679ac346088f4e73f4286426eafcba70377",
      "b333af2bdb6a4f6207a1e821aaaff9a8bb1adf02",
      "e7e32ed1be21159e0854fa18739209c0ce74d1164342206ab7402159ad71d4bc"
    ]
  },
  "strmt7/FlitzRAM": {
    ".gitattributes": [
      49043,
      "4b71f9710b5edba0829225a5a6d6887be2be83b0079b47c4a0de83bf64765173",
      "d2fa9655a2db3bc977f202372589375f2e4d6212",
      "bef414afb3be12f805e57027063f2cdb6621988d435e172a35722efbec3530f0"
    ],
    "LICENSE": [
      2413,
      "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
      "129ec85614fa8c7303afb4bf4cd14c599a160091",
      "99997b40fdb0003cc77f75994e3e4c199ff9a35e37bc7c13a573d8b93f7ebdda"
    ],
    "LICENSES/AGPL-3.0.txt": [
      34523,
      "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
      "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
      "f411c2535762f7fd99c56d45b0942ddc78395144f5f47ea9ddd78814093fb966"
    ],
    "LICENSES/Flitz-Noncommercial-1.0.txt": [
      5540,
      "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
      "7dafd828d1f94866e424e72f33587d9e8c20cb66",
      "243d5c5e28f2e95678596d21cfaf97e1ad1f3815f7e75ee7257f690869b1336a"
    ],
    "LICENSING.md": [
      223477,
      "d784305cff3b5856188c0018c6a65a2f2439c5a531746d00a2646f96a7463156",
      "f48ce12391da1c7b3ae53ac95235816aba8711f7",
      "23cb37d60a01b2634fb7ca6894c0f97ad3f674c25035221506fb8499ce1d90a6"
    ],
    "RELEASE-DEPENDENCIES.md": [
      9542,
      "01b3c8160e95854a4a43628a37d92909f92152305c9260714fc4e02134146cdf",
      "9037778d57cdfd4db885d3cc6b54cac2faebf505",
      "363b0d28d8e63b29224bcaee196a74aef030ce2e34595a11113a0cd75735a13e"
    ],
    "research/common_cpu_block/CMakeLists.txt": [
      72882,
      "c4baacb75e528d6dfe46b62968829729d636838cfc641ea791f1bdd33b023736",
      "b7df668d48bb02ed83dfa81bc0564f3cce7f3ce9",
      "622a60fbe88c752e29a3611d88d0cffb22083867aa69647d4217e8c608265935"
    ],
    "research/common_cpu_block/block_codec_v1.cpp": [
      27906,
      "c8a5ae8e77ea326d8fbf3b2270e1ca9cc3a4f4473634a8f5633ed457424e088f",
      "245a449a0f03cf285018bb98ac882959bb91de63",
      "cfc52ed7d29de11450405189352965fd579170651d26008b656b2efe2420f19a"
    ],
    "research/common_cpu_block/block_codec_v1.hpp": [
      3194,
      "4f141e3f81a536f1ab9c6c5969e69758e8d1ac2bc55883c8608578b6fd771dbe",
      "06545be99f7c6cdb443975399cf35a467ccb49dd",
      "bf49ec46d0591f331bd946991e1625e3698860a21952ffd1f7a1e4a5e00eda4f"
    ],
    "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": [
      837,
      "0426453b861402b385ca0fb3972e9e6c2b84d29890923a495c37c0a7bd51bdee",
      "1a4d803d611714763970b29cf3f3f1b517b5814a",
      "5a1951eea3c941355bd0baddf64bc3c8cdd3b1e40006a51c187865f85281ae13"
    ],
    "research/common_cpu_block/block_codec_v1_wire.hpp": [
      9047,
      "870c1c8ffda16a3132810133a09bc1bbe2fe3ea167637c98a5805dd4be3aa908",
      "f759769e9cfe03dfc99c2161539b0ea15a3ba4b8",
      "fe22d2fd27d83cfc4f6fd488b58709a764a99537645bb7fe1d914cc92dfc3344"
    ],
    "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": [
      11466,
      "467eb3d021385715954c74b1a15427eb105045836ded53ef49e6c869bac44214",
      "da2f1cb4184f03071603e04c36b7f468e1b78947",
      "636a138aa7185fd6d1c1d6071addeaeb02ed4ac19448a552b9e764e1812471ee"
    ],
    "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": [
      8623,
      "3bd7c03ced28c426d79825a7c0524b01f21dafafa47c945238728f420feb48fa",
      "d7029f933cb5b197319591aa26991826510cd0a9",
      "8192ba81c672b07f8171ff423832ceaee3209a5fc87d19e633fe91bb1ddc3b00"
    ],
    "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": [
      12733,
      "50f78e3cb3cd75c565a781cab3207ef5433b2b7d672f05e6eb2c2fb6b7340e3b",
      "ab9b6adb308ce7a392c40f9e1b4bc14fcbe98bcd",
      "d4064749dc04d91160684ce8be26b1514033b672c76634a9ddebf5d9bb863614"
    ],
    "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": [
      1308,
      "5add6c1f5de679dbb35c6751b99e6519162eac5ecc17c6c338f1f1a9d5e604e6",
      "8b16600ac07d0cf4c7384184baec21f5661c0f2a",
      "4e67baed39020dee4f3d570fc1541088cfc0c1f87f63f751f60807d2e097b26e"
    ],
    "research/decimal_lane/context_rank/context_rank_frame.hpp": [
      11003,
      "60b9be936defadd2d1d7ee661ea2566c2d5a98881ca7d74c39fc14fe4badc18d",
      "f457dd1295f90e94af005826789d6ed2b1c55b03",
      "21117d058b8319ee4c906dc181a2070c73e9dcb96e5dfc77f1a7ae55780957d5"
    ],
    "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": [
      11312,
      "11a83e720194730cdadcb663fbaab2a4d1a0126ffaab94787c63077f49e80575",
      "6b20951464ae566a08d26b3459799d220d17661b",
      "9ce9e805c621d807cb8fbd1674ccc334e4f5b564cda377c1adcf60653e3de59e"
    ],
    "research/decimal_lane/context_rank/context_rank_oracle.hpp": [
      12302,
      "a73e03dd90074ee96255c77852af45619d378ea64d17ec934ac9e1a99ab9d1c3",
      "d6f18dae8473c59e2afae37e674c864083cc7b29",
      "9c248ca1a158b33fc1d732f13bd5bb9b1b82c0a55d9fc69fc85fb5cfbbc83bdf"
    ],
    "research/decimal_lane/context_rank/context_rank_reference.hpp": [
      15402,
      "b12de86c4eaccb9c9565152076715a7a15ab3f2e31d926319eba2366404ad5a2",
      "d5a63ae41d4e1ad0420d6c640213c4ef06757ef9",
      "449deeb512eb8b23126d5475cf9056d50bc8b816f4d9576db6b4cd122e297a3a"
    ],
    "research/decimal_lane/context_rank/cr_jl_oracle.hpp": [
      16867,
      "f8c4de6038ecd04def57cae534dd03bf226981d128b78ba7fbd39062a7890627",
      "c19248ddd6e88e340c39cec30a4f27e1e1d5f77a",
      "5c4592dad3ca8f029594a2a4fffe4ddf364294c3fe01a062fedba924a84f01e7"
    ],
    "research/decimal_lane/context_rank/cr_jl_reference.hpp": [
      16576,
      "0a02a766ab47697089be0a8257287a8171c74a096cd7a6af5646e80bc815e6b2",
      "07968dcdfb5a8288232c3c4830fd62619bd763b4",
      "859e337c8350a6c0d56a0f463ba645da47934ebf61cec186f26366a40a44f56e"
    ],
    "research/decimal_lane/context_rank/cr_jl_types.hpp": [
      1579,
      "2dd255743f43df0829cea98c5f6f7d8a72c53c4537b5059cd71f4072c3cd1c65",
      "58b22e22c6ec20470b6c70f9e65af310c8145fe2",
      "26bf9ad8df58681be6b2544357375f4a56d14b669083c90f82dbcf63322f2024"
    ],
    "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": [
      18753,
      "150b662c71824f8af544997ab4b92112c220cb6f37c96ccecbc589609bc3d4d5",
      "e128986bb8023adf7921425ccf27a86a0883f3f6",
      "40e0ad5342b32aa2dc9d35995f6073f8ba7b8b3541aa7caef37bdd8daa9afea0"
    ],
    "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": [
      19065,
      "1906b22e3c34689169e1af19bae66f89792ca60594aa744efbcc41844eadffc0",
      "4ac89f06549cd67a1a9cb636f41df5d28363f1d4",
      "607d3d3f53556e309146f5270b100ca62ad91bc2f4a35bfe3637e126533b4a44"
    ],
    "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": [
      16072,
      "975b2d7e8d346ccd777a895a7ca09af1737a14b7f68871af45c23b3d8fb641eb",
      "81da2c6a6857bcdcf160e1ccc9714a315ec62330",
      "be075053e5e675621782b61cc4475f7e5bdac2d7c1da0a46bca673f732413b45"
    ],
    "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": [
      15647,
      "120e1a5268f1e3e64d852db0bc355f41ffd8a6e8c8b90819bc32fbc0d5bc0b7e",
      "6c097a5e156fbe4d877c349286bd681fbcc9fe6f",
      "ed624706eb71186e0ebd2201601421feb49322ae210efadb8547c4fdcc678ebb"
    ],
    "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": [
      18893,
      "c1838a4b1eb2a56ae37c7802cd6410f4c0c346be40aaa8a9534558f3c01e308a",
      "212b748b26c3b435221012a290c1eb1f142a7266",
      "495ef6ac6d4c2f294e7935307c10b361b92c1a985cf7ef75741bb358061343bc"
    ],
    "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": [
      18339,
      "cf3a81814f4e09a87a4280496140b16541ecb1bdb034b8a36e050fb2ddf45423",
      "92b89ee2914b745b6757d327519f94a74baf7e5f",
      "808d6eef9657dc09b082cc588fcb3576602eba7bf17662400290e9390216c68d"
    ],
    "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": [
      11826,
      "85afb195a08e614ca8ddc85006812766903dfbaf899404fa783b71e49fee26ec",
      "35a24a9d875631706a504aabc68436c3ae8a13e7",
      "7aa96ec9e35a33cc2d5ce0760fe5304dd573ff95be7794899c99810f34f3b120"
    ],
    "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": [
      11509,
      "10352a4984b359c54a795e29a96dc165e082831e8b15e9854592fcf334469480",
      "0ee50e7e3200c6a9bdeab894ac6c53eb917fe81d",
      "18ca04d87ed9d2cac96844896431d27c1c5ce65d0695f74e3261011d24036264"
    ],
    "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": [
      17566,
      "7344c479f733d233decfe773fca762060b9bacb741f296e6c61cbee0d94bbc5e",
      "e89166c9a8a71082ef56b56d9143491cd42e9211",
      "099cd7ca3ca0279a9b1949dd5442149d6c5da3cc48dbca5174bf024a8fed8cec"
    ],
    "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": [
      17894,
      "45b95d0d02a15a779cf4e6d2a8dd38b846a0aafc6d07d5b127fd3fde71474e09",
      "7c1e8a5c37848c0eee7498812ba2b234270d655c",
      "0c8a98a11f6b99a95f09c295fb643452023b353ef76ed305f4144b3c748d900e"
    ],
    "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": [
      18646,
      "fa8e60e1313a32b5970ae3d57400d16f0917765a618e73f838962af657504eeb",
      "f4e43637c14e04eb6744eaa88e05825374ba0cf3",
      "56cdfb168efb8c821f5006af52e5c7da0e529cf7eb3c9be78c36408c395823e7"
    ],
    "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": [
      17087,
      "c06db97dcbfdaf3d1bdfbba8be804112e042c190ee6ff06e150ccc27dd5733ab",
      "39e1b96aee9bcc6d167247ae2667c88fe4b6d2c0",
      "cea7485fba3df72c724373488d2330c2de99b685d3a418c959857c323a4fbc00"
    ],
    "research/decimal_lane/context_rank/cr_jt_oracle.hpp": [
      13366,
      "36993df8a686b4aea41e0b28083de69997fe33bc1871a21825acd5937b8c7575",
      "91163a444bb3a590d9ec52d1646859a3b0106dde",
      "5cb037e05785ca8a1ec5e49503f6570354191ac674466a4b2807bd8144328aae"
    ],
    "research/decimal_lane/context_rank/cr_jt_reference.hpp": [
      14102,
      "64a8bf7bdb47c9cd4c6726b72aa2fb0e967b275242d5234b7a0e1676db40be45",
      "67512f03d919b60bbc7e526f8e7cbbfe36a0d26a",
      "4c664660f7ea196586e2fe2ca23a3470278da3c9846129de95f659e2e0c7c51a"
    ],
    "research/decimal_lane/context_rank/cr_jt_types.hpp": [
      2258,
      "0ba6b7b001d4ff8b79fe9fdb742ff551c9761a977a12d5285eaea7d72e3bdff9",
      "0a0e731f9fb55e3a2bb1d7d58e8826f3e4ab66a8",
      "08f5bf72579cea35853d7edb4ee8baf5cdd99e271053e996a7fd7199fbaf4795"
    ],
    "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": [
      22230,
      "cf21ef973b481e3ff59ebf24a4a97cfc4a92f23048836ea511fb22c6e8df673b",
      "dc19a5ab6e46878a377aaf06fc7855413c80e737",
      "7207802f4af0f124bb51effae16684b85f36cc5ff8f2d9d17d56757826083aac"
    ],
    "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": [
      4031,
      "a8674defbd19a3b5844d5347af5ad4194b38a0c205cea64d3280956e4277553d",
      "979dc9dbd953a5645bb9d5788344b6bb97dbdd4b",
      "b38a79303135418e632584b5b9bf5b21cec8888c08416e53d4b4c6cc646427c0"
    ],
    "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": [
      2199,
      "9e2cb1dde3919306bb7dedcd53ff7d7bc8517b92964607aead5f2224a94e77e9",
      "5330a1e8f5ba42e981055a713f7d050c561bdb08",
      "069c78fd712076b4b321217f4469be3bf1e06665f4a1de04cb2c3c55a806b28f"
    ],
    "tools/ci/flitz_license_provenance.py": [
      25352,
      "37fb8c8e299e232d490df8adaaf0d679ac346088f4e73f4286426eafcba70377",
      "b333af2bdb6a4f6207a1e821aaaff9a8bb1adf02",
      "e7e32ed1be21159e0854fa18739209c0ce74d1164342206ab7402159ad71d4bc"
    ]
  }
}""")
SHIPPING_MAX_ROLE = 2 * MIB
SHIPPING_MAX_HELD = 8 * MIB
ROLES = tuple(sorted({*("tools/ci/" + n for n in SHARED + SUPPORT), ACTOR, HOST_TEST, *COMMERCE_SOURCE_ROLES}))
MODULE_ORDER = (
    "flitz_security_coverage",
    "flitz_native_coverage_hosted",
    "flitz_security_route",
    "flitz_security_event_route",
    "flitz_security_current_receipt",
    "flitz_configured_route_adapter",
    "flitz_private_store_evidence",
    "flitz_store_audit_contract",
    "flitz_store_audit_security",
    "flitz_store_audit_policy",
    "flitz_store_ui_selector",
    "flitz_store_preflight_native_route",
    "flitz_store_preflight",
    "test_flitz_private_store_evidence",
    "test_flitz_store_audit_security",
    "test_flitz_store_audit_policy",
    "test_flitz_store_ui_selector",
    "test_flitz_configured_route_adapter",
    "test_flitz_store_preflight_native_route",
    "test_flitz_store_preflight",
    "flitz_clean_shipping_closure",
    "test_flitz_clean_shipping_closure",
    "test_flitz_store_preflight_hosted",
)
TEST_COUNTS = {
    "test_flitz_private_store_evidence": 11,
    "test_flitz_store_audit_security": 17,
    "test_flitz_store_audit_policy": 13,
    "test_flitz_store_ui_selector": 14,
    "test_flitz_configured_route_adapter": 16,
    "test_flitz_store_preflight_native_route": 12,
    "test_flitz_store_preflight": 12,
    "test_flitz_clean_shipping_closure": 9,
    "test_flitz_store_preflight_hosted": 22,
}
PYTHON = pathlib.Path("/usr/bin/python3.12")
GIT = pathlib.Path("/usr/bin/git")
PYTHON_PIN = (8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f")
GIT_PIN = (4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801")
POLICY = "d0c5c203358a78bf5bfe4c8d2cf560c51752991c76e11ca68c907785f66c2098"
STOCK_PATH = ["/usr/lib/python312.zip", "/usr/lib/python3.12", "/usr/lib/python3.12/lib-dynload"]
ARCHIVE_NAME = "flitz-store-preflight-source-r2"
SEALS = 0x2F
PHASE = "runtime"


class Hold(ValueError):
    """Fixed refusal label, never supplied data."""


def need(ok, reason="HOSTED_PREFLIGHT"):
    if not ok:
        raise Hold(reason)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def native_blob(fmt, raw):
    return hashlib.new(fmt, b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw, usedforsecurity=False).hexdigest()


def strong(value):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{64}", value) is not None


def oid(value, width, zero=False):
    return (
        type(value) is str
        and re.fullmatch("[a-f0-9]{" + str(width) + "}", value) is not None
        and (zero or value != "0" * width)
    )


def normalize(env, obj):
    need(
        type(env) is dict and set(env) == set(FIELDS) and all(type(v) is str and len(v) <= 4096 for v in env.values()),
        "ENV_SHAPE",
    )
    repo = env["GITHUB_REPOSITORY"]
    need(repo in REPOS and env["GITHUB_REPOSITORY_OWNER"] == "strmt7", "REPOSITORY")
    fmt, width = REPOS[repo]
    head = env["GITHUB_SHA"]
    need(
        env["GITHUB_REF"] == "refs/heads/main"
        and env["GITHUB_REF_TYPE"] == "branch"
        and env["GITHUB_SERVER_URL"] == "https://github.com"
        and env["RUNNER_ENVIRONMENT"] == "github-hosted"
        and env["RUNNER_OS"] == "Linux"
        and env["RUNNER_ARCH"] == "X64"
        and env["ImageVersion"] == IMAGE
        and oid(head, width)
        and env["GITHUB_WORKFLOW_SHA"] == head
        and env["GITHUB_WORKFLOW_REF"] == repo + "/" + WORKFLOW + "@refs/heads/main"
        and env["GITHUB_RUN_ATTEMPT"] == "1"
        and re.fullmatch(r"[1-9][0-9]{0,31}", env["GITHUB_RUN_ID"]) is not None,
        "PROVIDER_METADATA",
    )
    need(type(obj) is dict and type(obj.get("repository")) is dict, "EVENT_SHAPE")
    r = obj["repository"]
    need(
        r.get("full_name") == repo
        and r.get("private") is False
        and r.get("fork") is False
        and r.get("default_branch") == "main",
        "EVENT_REPOSITORY",
    )
    name = env["GITHUB_EVENT_NAME"]
    before = after = created = expected = None
    if name == "push":
        before, after, created = obj.get("before"), obj.get("after"), obj.get("created")
        need(
            obj.get("ref") == "refs/heads/main"
            and after == head
            and oid(before, width, zero=True)
            and before != after
            and type(created) is bool
            and created == (before == "0" * width)
            and obj.get("forced") is False
            and obj.get("deleted") is False
            and env["FLITZ_EXPECTED_HEAD"] == "",
            "EVENT_PUSH",
        )
    elif name == "schedule":
        need(obj.get("schedule") == SCHEDULE and env["FLITZ_EXPECTED_HEAD"] == "", "EVENT_SCHEDULE")
    elif name == "workflow_dispatch":
        need(
            obj.get("ref") in ("main", "refs/heads/main")
            and type(obj.get("inputs")) is dict
            and set(obj["inputs"]) == {"expected_head"}
            and obj["inputs"]["expected_head"] == env["FLITZ_EXPECTED_HEAD"] == head,
            "EVENT_MANUAL",
        )
        expected = head
    else:
        raise Hold("EVENT_UNTRUSTED")
    return {
        "schema": "flitz-native-route-event/1",
        "repository": repo,
        "format": fmt,
        "head": head,
        "workflowSHA": head,
        "ref": "refs/heads/main",
        "event": name,
        "run": env["GITHUB_RUN_ID"],
        "attempt": 1,
        "public": True,
        "forced": False,
        "deleted": False,
        "created": created,
        "before": before,
        "after": after,
        "expectedHead": expected,
    }


def check_expected(expected):
    need(type(expected) is dict and set(expected) == set(ROLES), "SOURCE_PIN_ROSTER")
    for _p, q in expected.items():
        need(
            type(q) is list
            and len(q) == 4
            and type(q[0]) is int
            and 0 < q[0] <= 2 * MIB
            and strong(q[1])
            and oid(q[2], 40)
            and oid(q[3], 64),
            "SOURCE_PIN_SHAPE",
        )


def stamp(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid, s.st_nlink, s.st_size, s.st_ctime_ns, s.st_mtime_ns)


def canonical_path(p):
    need(p.is_absolute() and p.resolve(strict=True) == p and not p.is_symlink(), "PATH_IDENTITY")


def held(p, cap, expected=None, source=False):
    canonical_path(p)
    fd = os.open(p, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as f:
        a = os.fstat(f.fileno())
        need(stat.S_ISREG(a.st_mode) and a.st_nlink == 1 and 0 < a.st_size <= cap, "HELD_REGULAR")
        if source:
            need(a.st_uid == os.geteuid() and not a.st_mode & 0o022, "HELD_SOURCE_OWNER")
        raw = f.read(a.st_size + 1)
        z = os.fstat(f.fileno())
    need(stamp(a) == stamp(z) == stamp(p.lstat()) and len(raw) == a.st_size, "HELD_REPEAT")
    actual = [len(raw), digest(raw), native_blob("sha1", raw), native_blob("sha256", raw)]
    need(expected is None or actual == expected, "HELD_PIN")
    return raw, stamp(a), actual


def protected_parent(path):
    need(path.is_absolute() and path.resolve(strict=True) == path, "STOCK_PARENT")
    for parent in (path, *path.parents):
        row = parent.lstat()
        need(
            stat.S_ISDIR(row.st_mode)
            and row.st_uid == row.st_gid == 0
            and not row.st_mode & 0o7022
            and not os.access(parent, os.W_OK),
            "STOCK_PARENT",
        )


def protected_file(path):
    need(path.is_relative_to(pathlib.Path("/usr")) and path.resolve(strict=True) == path, "STOCK_PATH")
    protected_parent(path.parent)
    a = path.lstat()
    empty = pathlib.Path("/usr/lib/python3.12/urllib/__init__.py")
    need(
        stat.S_ISREG(a.st_mode)
        and a.st_uid == a.st_gid == 0
        and a.st_nlink == 1
        and not a.st_mode & 0o7022
        and not os.access(path, os.W_OK)
        and ((path == empty and a.st_size == 0) or (path != empty and 0 < a.st_size <= 64 * MIB)),
        "STOCK_FILE",
    )
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    with os.fdopen(fd, "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(a), "STOCK_OPEN")
        total = 0
        h = hashlib.sha256()
        while total < a.st_size:
            b = stream.read(min(MIB, a.st_size - total))
            need(0 < len(b) <= a.st_size - total, "STOCK_READ")
            h.update(b)
            total += len(b)
        need(stream.read(1) == b"" and stamp(os.fstat(stream.fileno())) == stamp(a), "STOCK_REPEAT")
    need(stamp(path.lstat()) == stamp(a), "STOCK_REPEAT")
    result = (total, h.hexdigest())
    need(
        path != empty or result == (0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        "STOCK_EMPTY",
    )
    return stamp(a), result


def protected_runtime():
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and sys.flags.optimize == 0
        and sys.version_info[:3] == (3, 12, 3)
        and sys.platform == "linux"
        and os.uname().machine == "x86_64"
        and pathlib.Path("/proc/self/exe").resolve(strict=True) == PYTHON
        and pathlib.Path(sys.executable) == PYTHON
        and os.geteuid() == os.getuid() > 0
        and os.getegid() == os.getgid() > 0
        and sys.path == STOCK_PATH,
        "RUNTIME",
    )
    paths = {PYTHON, GIT}
    for path in map(pathlib.Path, STOCK_PATH):
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    for name, module in tuple(sys.modules.items()):
        if name == "flitz_store_preflight_hosted" or name in MODULE_ORDER:
            continue
        spec = getattr(module, "__spec__", None)
        origin = getattr(spec, "origin", None)
        if origin is not None and origin not in ("built-in", "frozen"):
            path = pathlib.Path(origin)
            need(path.is_absolute(), "STOCK_ORIGIN")
            paths.add(path.resolve(strict=True))
        locations = getattr(spec, "submodule_search_locations", None)
        if locations is not None:
            need(len(locations) <= 16, "STOCK_LOCATIONS")
            for location in locations:
                protected_parent(pathlib.Path(location).resolve(strict=True))
    with pathlib.Path("/proc/self/maps").open("rb") as stream:
        raw = stream.read(MIB + 1)
    need(len(raw) <= MIB, "STOCK_MAP_CAP")
    for line in raw.decode("utf-8", "strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = pathlib.Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"), "STOCK_MAP_PATH")
            paths.add(path.resolve(strict=True))
    need(1 <= len(paths) <= 256, "STOCK_ROLE_CAP")
    result = {}
    total = 0
    for path in sorted(paths):
        row = protected_file(path)
        total += row[0][6]
        need(total <= 160 * MIB, "STOCK_BYTE_CAP")
        result[str(path)] = row
    need(result[str(PYTHON)][1] == PYTHON_PIN and result[str(GIT)][1] == GIT_PIN, "STOCK_TOOL")
    return result


def copy_fixtures(work, source):
    directory = work / "fixtures"
    directory.mkdir(mode=0o700)
    marked = {}
    for name in SHARED:
        path = "tools/ci/" + name
        raw, _stamp, actual = source[path]
        p = directory / name
        with p.open("xb") as f:
            os.fchmod(f.fileno(), 0o400)
            need(f.write(raw) == len(raw), "PRIVATE_FIXTURE_WRITE")
            f.flush()
            os.fsync(f.fileno())
        mark = held(p, len(raw), actual)
        need(mark[0] == raw and stat.S_IMODE(mark[1][2]) == 0o400, "PRIVATE_FIXTURE_REPEAT")
        marked[p] = mark
    return directory, marked


class Guard:
    """Process-local sticky audit boundary for already pinned original source.

    This does not claim a kernel sandbox. Native operations are limited to
    the current exact stock observer's finite command/output roles; imports
    and pure tests cannot create processes or write named files.
    """

    DENY = {
        "os.chdir",
        "os.chmod",
        "os.chown",
        "os.exec",
        "os.fork",
        "os.forkpty",
        "os.kill",
        "os.link",
        "os.mkdir",
        "os.posix_spawn",
        "os.remove",
        "os.rename",
        "os.rmdir",
        "os.symlink",
        "os.system",
        "os.truncate",
        "os.utime",
        "os.setxattr",
        "os.removexattr",
        "shutil.copyfile",
        "shutil.copymode",
        "shutil.copystat",
        "shutil.rmtree",
        "tempfile.mkstemp",
        "tempfile.mkdtemp",
    }

    def __init__(self, work):
        self.work = work
        self.phase = "import"
        self.sticky = False
        self.probes = 0
        self.argv = None
        self.env = None
        self.write_paths = set()
        self.pending = False
        self.launches = 0
        self.directs = 0
        sys.addaudithook(self.audit)
        sys.audit("flitz.preflight.guard", "fixed-original-source")
        self.clean()
        need(self.probes == 1, "PURE_AUDIT_ACTIVE")

    def refuse(self):
        self.sticky = True
        raise Hold("SOURCE_AUDIT_REFUSAL")

    def clean(self):
        need(not self.sticky, "SOURCE_AUDIT_STICKY")

    def audit(self, name, args):
        if name == "flitz.preflight.guard":
            if self.probes or args != ("fixed-original-source",):
                self.refuse()
            self.probes = 1
            return
        if name == "subprocess.Popen":
            if (
                self.phase != "native"
                or not self.pending
                or self.launches != 0
                or type(args) is not tuple
                or len(args) != 4
                or args[0] != str(GIT)
                or args[1] != self.argv
                or not isinstance(args[2], (str, pathlib.Path))
                or os.fspath(args[2]) != str(self.work)
                or args[3] != self.env
            ):
                self.refuse()
            self.launches = 1
            self.directs += 1
            return
        if name == "os.killpg":
            # The exact prior stock observer owns its original child/group.
            # Only its bounded timeout/absence probes in this operation apply.
            if (
                self.phase != "native"
                or not self.pending
                or self.launches != 1
                or len(args) != 2
                or type(args[0]) is not int
                or args[0] <= 0
                or args[1] not in (0, signal.SIGKILL)
            ):
                self.refuse()
            return
        if name in self.DENY or name.startswith(("socket.", "ctypes.", "subprocess.")):
            self.refuse()
        if name == "open" and len(args) == 3:
            path, mode, flags = args
            writing = (type(mode) is str and any(ch in mode for ch in "wax+")) or (
                type(flags) is int and flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
            )
            if writing:
                if self.phase != "native" or type(path) is not str or type(flags) is not int:
                    self.refuse()
                exact_create = flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_TRUNC | os.O_APPEND)
                allowed = path in self.write_paths and exact_create == (os.O_WRONLY | os.O_CREAT | os.O_EXCL)
                devnull = self.pending and path == "/dev/null" and exact_create == os.O_RDWR
                if not (allowed or devnull):
                    self.refuse()

    def native(self):
        self.clean()
        need(self.phase == "import", "AUDIT_PHASE")
        self.phase = "native"

    def request(self, path, operation):
        self.clean()
        need(
            self.phase == "native"
            and not self.pending
            and not self.write_paths
            and path.parent == self.work
            and path.name in ("current.stdin", "prior.stdin"),
            "AUDIT_REQUEST",
        )
        self.write_paths = {str(path)}
        try:
            return operation()
        finally:
            self.write_paths.clear()
            self.clean()

    def observe(self, label, argv, env, operation):
        self.clean()
        need(
            self.phase == "native"
            and not self.pending
            and not self.write_paths
            and self.directs < 13
            and re.fullmatch(r"[a-z0-9-]+", label) is not None,
            "AUDIT_NATIVE",
        )
        self.argv, self.env = list(argv), dict(env)
        self.pending = True
        self.launches = 0
        self.write_paths = {
            str(self.work / (label + ".stdout")),
            str(self.work / (label + ".stderr")),
            str(self.work / ("receipt-" + label + ".json")),
            str(self.work / ("hold-" + label + ".json")),
        }
        try:
            result = operation()
            need(self.launches == 1, "AUDIT_NATIVE_COUNT")
            return result
        finally:
            self.pending = False
            self.argv = self.env = None
            self.write_paths.clear()
            self.clean()

    def pure(self, count):
        self.clean()
        need(
            self.phase == "native"
            and self.directs == count
            and count in (10, 13)
            and not self.pending
            and not self.write_paths,
            "AUDIT_PURE_PHASE",
        )
        self.phase = "pure"


def archive_bytes(source):
    names = tuple(name + ".py" for name in MODULE_ORDER)
    need(len(names) == len(set(names)) == 23, "ARCHIVE_ROLES")
    stream = io.BytesIO()
    with zipfile.ZipFile(stream, "w", compression=zipfile.ZIP_STORED, allowZip64=False) as archive:
        for name in names:
            body = source["tools/ci/" + name][0]
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            archive.writestr(info, body)
    raw = stream.getvalue()
    need(0 < len(raw) <= 2 * MIB, "ARCHIVE_CAP")
    with zipfile.ZipFile(io.BytesIO(raw), "r") as archive:
        need(tuple(archive.namelist()) == names and archive.comment == b"", "ARCHIVE_NAMES")
        for info in archive.infolist():
            need(
                info.compress_type == zipfile.ZIP_STORED
                and not info.flag_bits
                and not info.extra
                and not info.comment
                and info.file_size == info.compress_size
                and archive.read(info) == source["tools/ci/" + info.filename][0],
                "ARCHIVE_BODY",
            )
    return raw


def exact_read(fd, extent):
    data = bytearray()
    while len(data) < extent:
        b = os.pread(fd, min(65536, extent - len(data)), len(data))
        need(0 < len(b) <= extent - len(data), "ARCHIVE_READ")
        data.extend(b)
    need(os.pread(fd, 1, extent) == b"", "ARCHIVE_TAIL")
    return bytes(data)


def identity_roster():
    expected = (importlib.machinery.BuiltinImporter, importlib.machinery.FrozenImporter, importlib.machinery.PathFinder)
    need(len(sys.meta_path) == 3 and all(a is b for a, b in zip(sys.meta_path, expected, strict=True)))
    need(len(sys.path_hooks) == 2 and sys.path_hooks[0] is zipimport.zipimporter)
    hook = sys.path_hooks[1]
    need(
        type(hook) is types.FunctionType
        and hook.__module__ == "_frozen_importlib_external"
        and hook.__qualname__ == "FileFinder.path_hook.<locals>.path_hook_for_FileFinder"
        and hook.__code__.co_filename == "<frozen importlib._bootstrap_external>"
        and hook.__code__.co_freevars == ("cls", "loader_details")
        and hook.__closure__ is not None
        and len(hook.__closure__) == 2
    )
    cls, details = (cell.cell_contents for cell in hook.__closure__)
    need(cls is importlib.machinery.FileFinder and type(details) is tuple and len(details) == 3)
    loader_roles = (
        (importlib.machinery.ExtensionFileLoader, importlib.machinery.EXTENSION_SUFFIXES),
        (importlib.machinery.SourceFileLoader, importlib.machinery.SOURCE_SUFFIXES),
        (importlib.machinery.SourcelessFileLoader, importlib.machinery.BYTECODE_SUFFIXES),
    )
    for (loader, suffixes), (want, want_suffixes) in zip(details, loader_roles, strict=True):
        need(loader is want and suffixes == want_suffixes)
    suffixes = importlib.machinery.EXTENSION_SUFFIXES
    need(
        type(suffixes) is list
        and suffixes == _imp.extension_suffixes()
        and 3 <= len(suffixes) <= 4
        and len(set(suffixes)) == len(suffixes)
        and suffixes[0] == ".cpython-312-x86_64-linux-gnu.so"
        and suffixes[-1] == ".so"
        and set(suffixes[1:-1]) <= {".abi3.so", ".abi3-x86_64-linux-gnu.so"}
        and ".abi3.so" in suffixes
        and importlib.machinery.SOURCE_SUFFIXES == [".py"]
        and importlib.machinery.BYTECODE_SUFFIXES == [".pyc"]
    )
    need(zipimport.__spec__.origin == "frozen")
    need(sys.path == STOCK_PATH)
    return tuple(sys.meta_path), tuple(sys.path_hooks)


def archive_spec(spec, name, importer, path):
    return (
        spec is not None
        and spec.name == name
        and spec.loader is importer
        and spec.has_location
        and spec.origin == path + "/" + name + ".py"
        and spec.submodule_search_locations is None
    )


def source_cache():
    outer = sys.modules["flitz_store_preflight_hosted"].__spec__
    importer = outer.loader
    need(
        type(importer) is zipimport.zipimporter
        and importer.prefix == ""
        and archive_spec(outer, "flitz_store_preflight_hosted", importer, importer.archive)
        and outer.origin == importer.archive + "/flitz_store_preflight_hosted.py",
        "OUTER_ARCHIVE",
    )
    cache = dict(sys.path_importer_cache)
    for path, loader in cache.items():
        if path == importer.archive:
            need(loader is importer, "OUTER_CACHE")
        else:
            need(
                type(path) is str
                and (path == STOCK_PATH[0] or path == STOCK_PATH[1] or path.startswith(STOCK_PATH[1] + "/"))
                and (loader is None or (type(loader) is importlib.machinery.FileFinder and loader.path == path)),
                "STOCK_CACHE",
            )
    need(
        type(zipimport._zip_directory_cache) is dict and set(zipimport._zip_directory_cache) == {importer.archive},
        "OUTER_ZIPCACHE",
    )
    return cache, dict(zipimport._zip_directory_cache)


def source_modules_match(before):
    return set(sys.modules) >= set(before) and all(sys.modules[k] is v for k, v in before.items())


class SealedModules:
    """A fixed ordinary zipimport archive from held source, no source exec/eval."""

    def __init__(self, source):
        self.raw = archive_bytes(source)
        self.fd = None
        self.importer = None
        self.path = None
        self.modules = {}
        self.cache_before = None
        self.zipcache_before = None
        self.modules_before = None
        self.hooks = None
        self.fixtures = None
        self.mark = None
        need(
            os.MFD_CLOEXEC == 1
            and os.MFD_ALLOW_SEALING == 2
            and fcntl.F_SEAL_WRITE == 8
            and fcntl.F_SEAL_SEAL == 1
            and fcntl.F_SEAL_SHRINK == 2
            and fcntl.F_SEAL_GROW == 4,
            "ARCHIVE_CONSTANTS",
        )
        self.fd = os.memfd_create(ARCHIVE_NAME, os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING | 0x8)
        try:
            initial = os.fstat(self.fd)
            need(
                self.fd >= 3
                and stat.S_ISREG(initial.st_mode)
                and not initial.st_mode & 0o111
                and initial.st_nlink == 0
                and initial.st_size == 0
                and (initial.st_uid, initial.st_gid) == (os.getuid(), os.getgid())
                and fcntl.fcntl(self.fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
                and fcntl.fcntl(self.fd, fcntl.F_GET_SEALS) == 0x20,
                "ARCHIVE_BIRTH",
            )
            offset = 0
            while offset < len(self.raw):
                n = os.write(self.fd, self.raw[offset:])
                need(type(n) is int and 0 < n <= len(self.raw) - offset, "ARCHIVE_WRITE")
                offset += n
            need(
                exact_read(self.fd, len(self.raw)) == self.raw and fcntl.fcntl(self.fd, fcntl.F_ADD_SEALS, 0x0F) == 0,
                "ARCHIVE_SEAL",
            )
            self.mark = stamp(os.fstat(self.fd))
            self.path = "/proc/self/fd/" + str(self.fd)
            self.repeat()
        except BaseException:
            self.close()
            raise

    def repeat(self):
        need(self.fd is not None and self.mark is not None and self.path is not None, "ARCHIVE_HELD")
        need(
            stamp(os.fstat(self.fd)) == self.mark == stamp(os.stat(self.path))
            and fcntl.fcntl(self.fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
            and fcntl.fcntl(self.fd, fcntl.F_GET_SEALS) == SEALS
            and os.readlink(self.path) == "/memfd:" + ARCHIVE_NAME + " (deleted)"
            and exact_read(self.fd, len(self.raw)) == self.raw,
            "ARCHIVE_REPEAT",
        )
        if self.importer is not None:
            need(
                sys.path == STOCK_PATH
                and identity_roster() == self.hooks
                and set(sys.path_importer_cache) == set(self.cache_before) | {self.path}
                and all(sys.path_importer_cache[k] is v for k, v in self.cache_before.items())
                and sys.path_importer_cache.get(self.path) is self.importer
                and set(zipimport._zip_directory_cache) == set(self.zipcache_before) | {self.path}
                and all(zipimport._zip_directory_cache[k] is v for k, v in self.zipcache_before.items())
                and type(zipimport._zip_directory_cache.get(self.path)) is dict
                and set(sys.modules) == set(self.modules_before) | set(MODULE_ORDER)
                and source_modules_match(self.modules_before)
                and all(
                    sys.modules.get(name) is module
                    and archive_spec(module.__spec__, name, self.importer, self.path)
                    and module.__package__ == ""
                    and module.__file__
                    == (
                        str(self.fixtures / (name + ".py"))
                        if name in ("test_flitz_store_audit_policy", "test_flitz_store_preflight")
                        else self.path + "/" + name + ".py"
                    )
                    for name, module in self.modules.items()
                ),
                "ARCHIVE_IMPORT_REPEAT",
            )

    def load(self, work, fixtures):
        need(
            sys.path == STOCK_PATH
            and self.path not in sys.path_importer_cache
            and self.path not in zipimport._zip_directory_cache
            and not set(MODULE_ORDER) & set(sys.modules)
            and sys.modules.get("flitz_store_preflight_hosted") is sys.modules[__name__]
            and sys.meta_path
            == [
                importlib.machinery.BuiltinImporter,
                importlib.machinery.FrozenImporter,
                importlib.machinery.PathFinder,
            ],
            "ARCHIVE_IMPORT_STATE",
        )
        warm = (
            sys.modules["__future__"],
            _imp,
            _strptime,
            binascii,
            calendar,
            collections,
            contextlib,
            copy,
            dataclasses,
            datetime,
            difflib,
            encodings.cp437,
            enum,
            linecache,
            locale,
            resource,
            signal,
            struct,
            subprocess,
            tokenize,
            traceback,
            typing,
            unittest,
            zlib,
        )
        need(
            all(type(module) is types.ModuleType and sys.modules.get(module.__name__) is module for module in warm),
            "STOCK_IMPORTS",
        )
        self.hooks = identity_roster()
        self.cache_before, self.zipcache_before = source_cache()
        self.modules_before = dict(sys.modules)
        self.fixtures = fixtures
        guard = Guard(work)
        self.importer = zipimport.zipimporter(self.path)
        need(
            type(self.importer) is zipimport.zipimporter
            and self.importer.archive == self.path
            and self.importer.prefix == "",
            "ARCHIVE_IMPORTER",
        )
        sys.path_importer_cache[self.path] = self.importer
        # Every selected role is preflighted before any ordinary source import,
        # including a role that may be imported transitively by an earlier one.
        for name in MODULE_ORDER:
            need(
                importlib.machinery.BuiltinImporter.find_spec(name) is None
                and importlib.machinery.FrozenImporter.find_spec(name) is None
                and archive_spec(self.importer.find_spec(name), name, self.importer, self.path)
                and archive_spec(
                    importlib.machinery.PathFinder.find_spec(name, [self.path]), name, self.importer, self.path
                ),
                "ARCHIVE_IMPORT_SPEC",
            )
        need(
            self.importer.find_spec("flitz_store_preflight_missing") is None
            and importlib.machinery.PathFinder.find_spec("flitz_store_preflight_missing", [self.path]) is None
            and identity_roster() == self.hooks
            and set(sys.modules) == set(self.modules_before)
            and source_modules_match(self.modules_before)
            and set(sys.path_importer_cache) == set(self.cache_before) | {self.path}
            and all(sys.path_importer_cache[k] is v for k, v in self.cache_before.items())
            and set(zipimport._zip_directory_cache) == set(self.zipcache_before) | {self.path}
            and all(zipimport._zip_directory_cache[k] is v for k, v in self.zipcache_before.items()),
            "ARCHIVE_PREFLIGHT_REPEAT",
        )
        guard.clean()

        def admit(name, module):
            need(
                len(self.modules) < len(MODULE_ORDER)
                and tuple(self.modules) == MODULE_ORDER[: len(self.modules)]
                and name == MODULE_ORDER[len(self.modules)],
                "ARCHIVE_IMPORT_ORDER",
            )
            need(
                type(module) is types.ModuleType
                and sys.modules.get(name) is module
                and archive_spec(module.__spec__, name, self.importer, self.path)
                and module.__package__ == ""
                and module.__file__ == self.path + "/" + name + ".py",
                "ARCHIVE_IMPORT_IDENTITY",
            )
            self.modules[name] = module
            for role in set(sys.modules) & set(MODULE_ORDER):
                loaded = sys.modules[role]
                need(
                    type(loaded) is types.ModuleType
                    and archive_spec(loaded.__spec__, role, self.importer, self.path)
                    and loaded.__package__ == ""
                    and loaded.__file__ == self.path + "/" + role + ".py",
                    "ARCHIVE_TRANSITIVE_IDENTITY",
                )
            need(
                set(sys.modules) <= set(self.modules_before) | set(MODULE_ORDER)
                and source_modules_match(self.modules_before),
                "ARCHIVE_UNPLANNED_IMPORT",
            )

        oldpath = list(sys.path)
        try:
            sys.path[:] = [self.path]
            # Keep all imports literal and ordered; each goes through the same sealed identity checks.
            admit("flitz_security_coverage", importlib.import_module("flitz_security_coverage"))
            admit("flitz_native_coverage_hosted", importlib.import_module("flitz_native_coverage_hosted"))
            admit("flitz_security_route", importlib.import_module("flitz_security_route"))
            admit("flitz_security_event_route", importlib.import_module("flitz_security_event_route"))
            admit("flitz_security_current_receipt", importlib.import_module("flitz_security_current_receipt"))
            admit("flitz_configured_route_adapter", importlib.import_module("flitz_configured_route_adapter"))
            admit("flitz_private_store_evidence", importlib.import_module("flitz_private_store_evidence"))
            admit("flitz_store_audit_contract", importlib.import_module("flitz_store_audit_contract"))
            admit("flitz_store_audit_security", importlib.import_module("flitz_store_audit_security"))
            admit("flitz_store_audit_policy", importlib.import_module("flitz_store_audit_policy"))
            admit("flitz_store_ui_selector", importlib.import_module("flitz_store_ui_selector"))
            admit("flitz_store_preflight_native_route", importlib.import_module("flitz_store_preflight_native_route"))
            admit("flitz_store_preflight", importlib.import_module("flitz_store_preflight"))
            admit("test_flitz_private_store_evidence", importlib.import_module("test_flitz_private_store_evidence"))
            admit("test_flitz_store_audit_security", importlib.import_module("test_flitz_store_audit_security"))
            admit("test_flitz_store_audit_policy", importlib.import_module("test_flitz_store_audit_policy"))
            admit("test_flitz_store_ui_selector", importlib.import_module("test_flitz_store_ui_selector"))
            admit("test_flitz_configured_route_adapter", importlib.import_module("test_flitz_configured_route_adapter"))
            admit(
                "test_flitz_store_preflight_native_route",
                importlib.import_module("test_flitz_store_preflight_native_route"),
            )
            admit("test_flitz_store_preflight", importlib.import_module("test_flitz_store_preflight"))
            admit("flitz_clean_shipping_closure", importlib.import_module("flitz_clean_shipping_closure"))
            admit("test_flitz_clean_shipping_closure", importlib.import_module("test_flitz_clean_shipping_closure"))
            admit("test_flitz_store_preflight_hosted", importlib.import_module("test_flitz_store_preflight_hosted"))
            need(tuple(self.modules) == MODULE_ORDER, "ARCHIVE_IMPORT_ORDER")
        finally:
            sys.path[:] = oldpath
        for name in ("test_flitz_store_audit_policy", "test_flitz_store_preflight"):
            # Existing pure fixture readers locate exact held data siblings
            # using __file__. Import origin remains the immutable archive spec.
            self.modules[name].__file__ = str(fixtures / (name + ".py"))
        guard.clean()
        self.repeat()
        return dict(self.modules), guard

    def close(self):
        ok = True
        if self.importer is not None:
            if sys.path_importer_cache.pop(self.path, None) is not self.importer:
                ok = False
            if type(zipimport._zip_directory_cache.pop(self.path, None)) is not dict:
                ok = False
            self.importer = None
            if self.cache_before is not None and (
                set(sys.path_importer_cache) != set(self.cache_before)
                or not all(sys.path_importer_cache[k] is v for k, v in self.cache_before.items())
                or set(zipimport._zip_directory_cache) != set(self.zipcache_before)
                or not all(zipimport._zip_directory_cache[k] is v for k, v in self.zipcache_before.items())
            ):
                ok = False
        fd = self.fd
        self.fd = None
        if fd is not None:
            try:
                os.close(fd)
            except OSError:
                ok = False
            try:
                fcntl.fcntl(fd, fcntl.F_GETFD)
            except OSError as error:
                if error.errno != errno.EBADF:
                    ok = False
            else:
                ok = False
        need(ok, "ARCHIVE_CLOSE")


def safe_test_suite(modules, guard):
    class Cap(io.StringIO):
        def __init__(self):
            super().__init__()
            self.extent = 0

        def write(self, text):
            need(type(text) is str and len(text) <= 65536 - self.extent, "PURE_STREAM_CAP")
            self.extent += len(text)
            return super().write(text)

    capture_out, capture_err = Cap(), Cap()
    need(guard.phase == "pure", "PURE_AUDIT_PHASE")
    for n, count in TEST_COUNTS.items():
        need(type(count) is int and count > 0 and n in modules, "PURE_FIXED_ROSTER")
    with contextlib.redirect_stdout(capture_out), contextlib.redirect_stderr(capture_err):
        for name, count in TEST_COUNTS.items():
            suite = unittest.defaultTestLoader.loadTestsFromModule(modules[name])
            need(suite.countTestCases() == count, "PURE_COUNT")
            result = unittest.TextTestRunner(verbosity=2).run(suite)
            need(
                result.testsRun == count
                and result.wasSuccessful()
                and not result.skipped
                and not result.expectedFailures
                and not result.unexpectedSuccesses,
                "PURE_RESULT",
            )
            guard.clean()
    need(sum(TEST_COUNTS.values()) == 126, "PURE_TOTAL")
    return 126


def shipping_role_pin(body):
    need(type(body) is bytes and 0 < len(body) <= SHIPPING_MAX_ROLE, "SHIPPING_BODY_EXTENT")
    return [len(body), digest(body), native_blob("sha1", body), native_blob("sha256", body)]


def shipping_profile(gate, repository, fmt, head, tree, native_rows, reviewed, held_roles):
    # The actual caller supplies independently reviewed full role pins from
    # SHIPPING_REVIEWED and native rows from the already-admitted tree.
    # No current body or live tree is allowed to supply its own approval.
    need(type(repository) is str and repository in REPOS, "SHIPPING_REPOSITORY")
    expected_fmt, width = REPOS[repository]
    need(fmt == expected_fmt and oid(head, width) and oid(tree, width), "SHIPPING_CONTEXT")
    need(type(native_rows) is dict and type(reviewed) is dict and type(held_roles) is dict, "SHIPPING_MAPS")
    shape = gate.SKELETON[repository]
    paths = tuple(sorted(shape["roles"]))
    need(len(paths) in (24, 14, 41) and set(reviewed) == set(held_roles) == set(paths), "SHIPPING_ROSTER")
    roles = []
    total = 0
    for path in paths:
        body = held_roles[path]
        approved = reviewed[path]
        need(
            type(approved) is list
            and len(approved) == 4
            and type(approved[0]) is int
            and 0 < approved[0] <= SHIPPING_MAX_ROLE
            and strong(approved[1])
            and oid(approved[2], 40)
            and oid(approved[3], 64),
            "SHIPPING_REVIEW_SHAPE",
        )
        need(type(body) is bytes and b"\r" not in body, "SHIPPING_BODY_LF")
        actual = shipping_role_pin(body)
        try:
            body.decode("utf-8", "strict")
        except UnicodeError:
            raise Hold("SHIPPING_BODY_UTF8") from None
        need(actual == approved, "SHIPPING_REVIEW_PIN")
        total += actual[0]
        need(total <= SHIPPING_MAX_HELD, "SHIPPING_BODY_CAP")
        native = native_rows.get(path)
        need(
            type(native) is tuple
            and len(native) == 3
            and type(native[2]) is int
            and native == ("100644", actual[2 if fmt == "sha1" else 3], actual[0]),
            "SHIPPING_NATIVE_PIN",
        )
        roles.append(
            {
                "path": path,
                "kind": shape["roles"][path],
                "mode": "100644",
                "bytes": actual[0],
                "sha256": actual[1],
                "git1": actual[2],
                "git256": actual[3],
            }
        )
    profile = {
        "schema": "flitz-clean-shipping-source-profile/1",
        "repo": repository,
        "head": head,
        "tree": tree,
        "format": fmt,
        "stage": "SOURCE_DEVELOPMENT_ONLY",
        "owner_grant": "CONDITIONAL_ORIGINAL_ONLY_TITLE_UNASSESSED",
        "release": "HOLD",
        "roles": roles,
        "targets": shape["targets"],
        "includes": shape["includes"],
        "shipping_payload": [],
        "external_rights": "UNASSESSED",
    }
    raw = gate.canonical(profile)
    result = gate.observe_source(raw, digest(raw), held_roles)
    need(
        result
        == {
            "state": "SOURCE_RELATION_ONLY",
            "release": "HOLD",
            "title": "UNASSESSED",
            "runtime_rights": "UNASSESSED",
            "fees": "UNASSESSED",
            "retail_terms": "UNASSESSED",
            "native_custody": "UNASSESSED",
            "store": "UNASSESSED",
            "package": False,
            "sign": False,
            "submit": False,
        },
        "SHIPPING_RESULT",
    )
    return raw, {
        "shippingState": "SOURCE_RELATION_ONLY",
        "shippingProfileSHA256": digest(raw),
        "shippingRoles": len(paths),
        "shippingBytes": total,
        "shippingRelease": "HOLD",
        "shippingTitle": "UNASSESSED",
    }


def shipping_custody_receipt(paths, rows):
    # Pure relation only; actual flags originate in the retained descriptor
    # owner below. This predicate does not authenticate caller-supplied flags.
    need(
        type(paths) is tuple
        and all(type(p) is str for p in paths)
        and paths == tuple(sorted(set(paths)))
        and len(paths) in (24, 14, 41)
        and type(rows) is tuple
        and len(rows) == len(paths),
        "SHIPPING_CUSTODY_ROSTER",
    )
    identities = set()
    for wanted, row in zip(paths, rows, strict=True):
        need(type(row) is tuple and len(row) == 4 and row[0] == wanted, "SHIPPING_CUSTODY_PATH")
        mark, repeated, retired = row[1:]
        need(
            type(mark) is tuple
            and len(mark) == 9
            and all(type(v) is int and v >= 0 for v in mark)
            and stat.S_ISREG(mark[2])
            and mark[5] == 1
            and mark[6] > 0
            and repeated is True
            and retired is True,
            "SHIPPING_CUSTODY_TERMINAL",
        )
        need(mark[:2] not in identities, "SHIPPING_CUSTODY_ALIAS")
        identities.add(mark[:2])
    return True


class ShippingOwnerFence:
    """Pure monotonic owner fence used by the actual descriptor owner."""

    def __init__(self, paths):
        self.paths = paths
        self.slots = []
        self.phase = "new"
        self.next_close = -1

    def begin_acquire(self):
        need(self.phase == "new" and not self.slots, "SHIPPING_FENCE_ACQUIRE")
        self.phase = "acquire_pending"

    def reserve_open(self, path, p):
        need(
            self.phase == "acquire_pending"
            and len(self.slots) < len(self.paths)
            and path == self.paths[len(self.slots)],
            "SHIPPING_FENCE_RESERVE",
        )
        slot = [path, p, None, "open_pending"]
        self.slots.append(slot)
        return slot

    def known_held(self, slot):
        need(
            self.phase == "acquire_pending"
            and self.slots
            and self.slots[-1] is slot
            and slot[3] == "open_pending"
            and type(slot[2]) is int
            and slot[2] >= 3,
            "SHIPPING_FENCE_HELD",
        )
        slot[3] = "held"

    def known_acquired(self):
        need(
            self.phase == "acquire_pending"
            and tuple(slot[0] for slot in self.slots) == self.paths
            and all(slot[3] == "held" for slot in self.slots),
            "SHIPPING_FENCE_ACQUIRED",
        )
        self.phase = "ready"

    def begin_repeat(self):
        need(
            self.phase in ("ready", "repeated") and all(slot[3] == "held" for slot in self.slots),
            "SHIPPING_FENCE_REPEAT",
        )
        # A new attempt consumes the prior known repeat.
        self.phase = "repeat_pending"

    def known_repeated(self):
        need(self.phase == "repeat_pending", "SHIPPING_FENCE_REPEATED")
        self.phase = "repeated"

    def begin_close(self):
        need(
            self.phase == "repeated" and all(slot[3] == "held" for slot in self.slots),
            "SHIPPING_FENCE_CLOSE",
        )
        self.phase = "close_pending"
        self.next_close = len(self.slots) - 1

    def reserve_close(self, slot):
        need(
            self.phase == "close_pending"
            and 0 <= self.next_close < len(self.slots)
            and self.slots[self.next_close] is slot
            and slot[3] == "held",
            "SHIPPING_FENCE_CLOSE_RESERVE",
        )
        slot[3] = "close_pending"

    def known_closed_slot(self, slot):
        need(
            self.phase == "close_pending"
            and 0 <= self.next_close < len(self.slots)
            and self.slots[self.next_close] is slot
            and slot[3] == "close_pending",
            "SHIPPING_FENCE_CLOSED_SLOT",
        )
        slot[3] = "closed"
        self.next_close -= 1

    def known_closed(self):
        need(
            self.phase == "close_pending" and self.next_close == -1 and all(slot[3] == "closed" for slot in self.slots),
            "SHIPPING_FENCE_CLOSED",
        )
        self.phase = "closed"

    def fail(self):
        # Keep every reserved/raw slot and prior known closure status. The
        # only possible successor is terminal refusal, not reopen or reclose.
        self.phase = "unknown"


class ShippingBodyOwner:
    """Fixed public source holds; no destructor retirement or retry on unknown."""

    def __init__(self, workspace, paths, native_rows, reviewed, excluded):
        self.workspace = workspace
        self.paths = paths
        self.native_rows = native_rows
        self.reviewed = reviewed
        self.identities = set(excluded)
        self.fence = ShippingOwnerFence(paths)
        self.owners = self.fence.slots
        self.rows = {}
        self.closed = False

    def acquire(self, fmt):
        self.fence.begin_acquire()
        try:
            return self._acquire(fmt)
        except BaseException:
            self.fence.fail()
            raise

    def _acquire(self, fmt):
        need(self.fence.phase == "acquire_pending", "SHIPPING_OWNER_INTERNAL_PHASE")
        need(
            type(self.paths) is tuple
            and len(self.paths) in (24, 14, 41)
            and self.paths == tuple(sorted(set(self.paths)))
            and set(self.reviewed) == set(self.paths)
            and not self.owners
            and not self.rows
            and not self.closed,
            "SHIPPING_OWNER_ROSTER",
        )
        total = 0
        for path in self.paths:
            expected = self.reviewed[path]
            need(
                type(expected) is list
                and len(expected) == 4
                and type(expected[0]) is int
                and 0 < expected[0] <= SHIPPING_MAX_ROLE
                and total <= SHIPPING_MAX_HELD - expected[0],
                "SHIPPING_OWNER_CAP",
            )
            p = self.workspace / path
            need(p.is_relative_to(self.workspace), "SHIPPING_OWNER_PATH")
            canonical_path(p)
            a = p.lstat()
            need(
                stat.S_ISREG(a.st_mode)
                and a.st_nlink == 1
                and a.st_uid == os.geteuid()
                and not a.st_mode & 0o133
                and a.st_size == expected[0],
                "SHIPPING_OWNER_REGULAR",
            )
            slot = self.fence.reserve_open(path, p)
            slot[2] = os.open(p, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
            # Raw descriptor is already retained in the pre-reserved slot.
            fd = slot[2]
            mark = stamp(os.fstat(fd))
            need(fd >= 3 and mark == stamp(a) and mark[:2] not in self.identities, "SHIPPING_OWNER_ALIAS")
            self.identities.add(mark[:2])
            raw = exact_read(fd, a.st_size)
            need(
                stamp(os.fstat(fd)) == mark == stamp(p.lstat())
                and shipping_role_pin(raw) == expected
                and self.native_rows.get(path) == ("100644", expected[2 if fmt == "sha1" else 3], expected[0]),
                "SHIPPING_OWNER_PIN",
            )
            self.rows[path] = (raw, mark)
            self.fence.known_held(slot)
            total += len(raw)
        need(set(self.rows) == set(self.paths), "SHIPPING_OWNER_COMPLETE")
        self.fence.known_acquired()
        return {p: self.rows[p][0] for p in self.paths}

    def repeat(self):
        self.fence.begin_repeat()
        try:
            self._repeat()
        except BaseException:
            self.fence.fail()
            raise

    def _repeat(self):
        need(self.fence.phase == "repeat_pending", "SHIPPING_OWNER_INTERNAL_PHASE")
        need(not self.closed and len(self.owners) == len(self.rows) == len(self.paths), "SHIPPING_OWNER_HELD")
        for path, p, fd, status in self.owners:
            need(status == "held", "SHIPPING_OWNER_REPEAT_SLOT")
            raw, mark = self.rows[path]
            canonical_path(p)
            need(
                stamp(os.fstat(fd)) == mark == stamp(p.lstat())
                and exact_read(fd, len(raw)) == raw
                and stamp(os.fstat(fd)) == mark == stamp(p.lstat()),
                "SHIPPING_OWNER_REPEAT",
            )
        self.fence.known_repeated()

    def close_known(self):
        self.fence.begin_close()
        try:
            self._close_known()
        except BaseException:
            self.fence.fail()
            raise

    def _close_known(self):
        need(self.fence.phase == "close_pending", "SHIPPING_OWNER_INTERNAL_PHASE")
        need(not self.closed and len(self.owners) == len(self.paths), "SHIPPING_OWNER_RETIRE")
        # On an exception or unknown result stop immediately. No finally,
        # later descriptor close, second attempt or successor is claimed.
        retired = []
        for slot in reversed(self.owners):
            self.fence.reserve_close(slot)
            path, _p, fd, _status = slot
            os.close(fd)
            try:
                fcntl.fcntl(fd, fcntl.F_GETFD)
            except OSError as error:
                need(error.errno == errno.EBADF, "SHIPPING_OWNER_CLOSE")
            else:
                raise Hold("SHIPPING_OWNER_CLOSE")
            self.fence.known_closed_slot(slot)
            retired.append(path)
        need(tuple(retired) == tuple(reversed(self.paths)), "SHIPPING_OWNER_REVERSE")
        rows = []
        for path, p, _fd, status in self.owners:
            need(status == "closed", "SHIPPING_OWNER_POST_SLOT")
            _raw, mark = self.rows[path]
            canonical_path(p)
            need(stamp(p.lstat()) == mark, "SHIPPING_OWNER_POST")
            rows.append((path, mark, True, True))
        need(shipping_custody_receipt(self.paths, tuple(rows)), "SHIPPING_OWNER_RECEIPT")
        self.fence.known_closed()
        self.closed = True


def observe_shipping(gate, workspace, repository, fmt, width, head, tree, source, doc, route):
    need(repository in SHIPPING_REVIEWED, "SHIPPING_REVIEW_REPOSITORY")
    paths = tuple(sorted(gate.SKELETON[repository]["roles"]))
    reviewed = SHIPPING_REVIEWED[repository]
    native_rows = route.census(doc["current"], width)
    owner = ShippingBodyOwner(workspace, paths, native_rows, reviewed, {v[1][:2] for v in source.values()})
    bodies = owner.acquire(fmt)
    owner.repeat()
    _private, result = shipping_profile(gate, repository, fmt, head, tree, native_rows, reviewed, bodies)
    owner.repeat()
    owner.close_known()
    need(owner.closed, "SHIPPING_OWNER_CLOSE")
    return result


def source_native_join(source, raw_doc, route, fmt, width):
    need(type(source) is dict and set(source) == set(ROLES) | {WORKFLOW}, "SOURCE_NATIVE_ROSTER")
    by_path = route.census(raw_doc["current"], width)
    for path, (body, _stamp, actual) in source.items():
        row = by_path.get(path)
        need(row is not None and row == ("100644", native_blob(fmt, body), actual[0]), "SOURCE_NATIVE_JOIN")


def run(expected, actor_path):
    global PHASE
    check_expected(expected)
    stock = protected_runtime()
    PHASE = "provider"
    workspace = pathlib.Path(os.environ["GITHUB_WORKSPACE"])
    temporary = pathlib.Path(os.environ["RUNNER_TEMP"])
    event_path = pathlib.Path(os.environ["GITHUB_EVENT_PATH"])
    for p in (workspace, temporary, event_path):
        canonical_path(p)
    need(
        workspace.is_dir()
        and temporary.is_dir()
        and workspace.stat().st_uid == os.geteuid()
        and not workspace.is_relative_to(temporary)
        and not temporary.is_relative_to(workspace)
        and event_path.is_relative_to(temporary),
        "WORKSPACE",
    )
    event_raw, event_stamp, event_pin = held(event_path, 2 * MIB)

    def unique(pairs):
        q = {}
        for k, v in pairs:
            need(k not in q, "EVENT_DUPLICATE")
            q[k] = v
        return q

    def nonfinite(_value):
        raise Hold("EVENT_NONFINITE")

    provider = json.loads(event_raw.decode("utf-8", "strict"), object_pairs_hook=unique, parse_constant=nonfinite)
    e = normalize({k: os.environ.get(k, "") for k in FIELDS}, provider)
    repo, head = e["repository"], e["head"]
    fmt, width = REPOS[repo]
    PHASE = "source"
    need(type(actor_path) is str and pathlib.Path(actor_path) == workspace / ACTOR, "ACTOR_PATH")
    canonical_path(pathlib.Path(actor_path))
    source = {p: held(workspace / p, expected[p][0], expected[p], source=True) for p in ROLES}
    source[WORKFLOW] = held(workspace / WORKFLOW, 2 * MIB, source=True)
    need(len({x[1][:2] for x in source.values()}) == len(source), "SOURCE_ALIAS")
    need(os.statvfs(temporary).f_bavail * os.statvfs(temporary).f_frsize >= 1024**3 + 64 * MIB, "STORAGE")
    os.umask(0o077)
    work = temporary / ("flitz-store-preflight-" + e["run"])
    need(not os.path.lexists(work), "WORK_EXISTS")
    work.mkdir(mode=0o700)
    home, tmp = work / "home", work / "tmp"
    home.mkdir(mode=0o700)
    tmp.mkdir(mode=0o700)
    directory, fixture_marks = copy_fixtures(work, source)
    archive = SealedModules(source)
    try:
        modules, guard = archive.load(work, directory)
        need(protected_runtime() == stock, "STOCK_IMPORT_REPEAT")
        guard.native()
        result = observe_and_test(
            modules,
            guard,
            archive,
            fixture_marks,
            workspace,
            temporary,
            event_path,
            event_raw,
            event_stamp,
            event_pin,
            provider,
            e,
            repo,
            head,
            fmt,
            width,
            stock,
            source,
            work,
            home,
            tmp,
        )
        guard.clean()
        archive.repeat()
        return result
    finally:
        archive.close()


def observe_and_test(
    modules,
    guard,
    archive,
    fixture_marks,
    workspace,
    temporary,
    event_path,
    event_raw,
    event_stamp,
    event_pin,
    provider,
    e,
    repo,
    head,
    fmt,
    width,
    stock,
    source,
    work,
    home,
    tmp,
):
    global PHASE
    host = modules["flitz_native_coverage_hosted"]
    coverage = modules["flitz_security_coverage"]
    route = modules["flitz_security_route"]
    native = modules["flitz_store_preflight_native_route"]
    event = modules["flitz_security_event_route"]
    preflight = modules["flitz_store_preflight"]
    PHASE = "checkout"
    gitdir = workspace / ".git"
    canonical_path(gitdir)
    need(gitdir.is_dir() and gitdir.stat().st_uid == os.geteuid(), "GIT_DIRECTORY")
    need(
        not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        ),
        "GIT_ALTERNATE",
    )
    config_raw, config_stamp, config_pin = held(gitdir / "config", 16384)
    host.checkout_config(config_raw, repo, fmt)
    env = host.clean_environment(str(home), str(tmp), os.environ["RUNNER_TRACKING_ID"])
    records = []
    commands = host.closed_git_argv(str(gitdir), str(workspace), fmt, head)

    def observe(label, argv, cap, stdin=None):
        body, output, pin = guard.observe(
            label,
            argv,
            env,
            lambda: host.observer(work, records, label, argv, env, cap, stdin, True),
        )
        need(type(body) is bytes and pin == (len(body), digest(body)) and output.parent == work, "NATIVE_CAPTURE")
        return body

    need(observe("version", commands["version"], 256) == ("git version " + GIT_VERSION + "\n").encode(), "GIT_VERSION")

    def checkout(label):
        need(observe(label + "-format", commands["format"], 32) == fmt.encode() + b"\n", "GIT_FORMAT")
        need(observe(label + "-head", commands["head"], 128) == head.encode() + b"\n", "GIT_HEAD")
        need(observe(label + "-top", commands["top"], 4096) == str(workspace).encode() + b"\n", "GIT_TOP")

    checkout("before")

    def snapshot(label, oid_value):
        cmd = host.closed_git_argv(str(gitdir), str(workspace), fmt, oid_value)
        commit = observe(label + "-commit", cmd["commit"], event.MAX_COMMIT)
        tree, parents = event.commit_identity(fmt, width, oid_value, commit)
        listing = observe(label + "-listing", cmd["listing"], native.MAX_LISTING)
        rows = coverage.parse_listing(fmt, listing)
        coverage.verify_native_trees(fmt, tree, rows)
        ids = sorted({h for _path, (_mode, kind, h) in rows.items() if kind == b"blob"})
        need(0 < len(ids) <= route.MAX_ROWS and all(route.oid(h, width) for h in ids), "NATIVE_OBJECTS")
        request = work / (label + ".stdin")
        raw = b"".join(h.encode("ascii") + b"\n" for h in ids)
        need(
            len(raw) <= 2 * MIB
            and guard.request(request, lambda: host.private(request, raw)) == (len(raw), digest(raw)),
            "SIZES_REQUEST",
        )
        sizes = observe(label + "-batch-check", cmd["sizes"], native.MAX_SIZES, request)
        native.size_rows(sizes, set(ids), width)
        return {"commit": commit, "listing": listing, "sizes": sizes}, parents

    PHASE = "native-metadata"
    current, parents = snapshot("current", head)
    previous = None
    if e["event"] == "push" and not e["created"] and parents and parents[0] == e["before"]:
        previous, _ = snapshot("prior", e["before"])
    checkout("after")
    need(
        all(
            row["rc"] == 0 and row["reason"] == "natural" and row["retired"] is True and not row["issues"]
            for row in records
        )
        and len(records) == (13 if previous is not None else 10),
        "NATIVE_RETIREMENT",
    )
    need(
        protected_runtime() == stock
        and held(event_path, 2 * MIB) == (event_raw, event_stamp, event_pin)
        and held(gitdir / "config", 16384) == (config_raw, config_stamp, config_pin),
        "AUTHORITY_REPEAT",
    )
    event_bytes = route.canonical(e)

    def pins(value):
        return None if value is None else {k: [len(v), digest(v)] for k, v in value.items()}

    approved = {"event": [len(event_bytes), digest(event_bytes)], "current": pins(current), "before": pins(previous)}
    relation, source_raw = native.derive(event_bytes, current, previous, approved, POLICY)
    need(type(source_raw) is bytes and relation["state"] == "NATIVE_METADATA_RELATION", "METADATA_RELATION")
    doc = route.decode(source_raw)
    source_native_join(source, doc, route, fmt, width)
    relation_raw = route.canonical(relation)
    shared = tuple(preflight.SharedRole("tools/ci/" + n, source["tools/ci/" + n][0]) for n in SHARED)
    matrix = source["tools/ci/flitz_store_audit_matrix.json"][0]
    # The pure preflight SourcePin/entrypoint exact interface is fixed
    # after its source freeze; no caller-crafted route result is accepted.
    pin = preflight.SourcePin(
        kind={
            "push": "PUSH_NATIVE_METADATA",
            "schedule": "SCHEDULE_NATIVE_METADATA",
            "workflow_dispatch": "MANUAL_NATIVE_METADATA",
        }[e["event"]],
        repository=repo,
        object_format=fmt,
        head=head,
        tree=doc["current"]["tree"],
        event=e["event"],
        ref=e["ref"],
        run=e["run"],
        attempt=1,
        event_before=e["before"],
        comparison_before=relation["comparisonBefore"],
        source_bytes=len(source_raw),
        source_sha256=digest(source_raw),
        native_relation_bytes=len(relation_raw),
        native_relation_sha256=digest(relation_raw),
        event_sha256=digest(event_bytes),
    )
    PHASE = "pure"
    guard.pure(len(records))
    count = safe_test_suite(modules, guard)
    result = preflight.preflight(source_raw, relation_raw, matrix, shared, pin)
    need(
        type(result) is dict
        and result["state"] == "SOURCE_PREFLIGHT_RELATION"
        and result["sourceSHA256"] == digest(source_raw)
        and result["nativeRelationSHA256"] == digest(relation_raw)
        and result["policySHA256"] == POLICY
        and result["sharedRoles"] == 18
        and result["sharedBytes"] == 379950
        and result["physicalAuthority"] == result["sourceAuthority"] == "EXTERNAL_PRECONDITION"
        and result["graphState"] == "UNASSESSED_NO_CURRENT"
        and result["actualCoverage"] == "UNASSESSED"
        and result["broadConfiguredRequired"] is True
        and result["existingMethodRetained"] is True
        and all(
            result[k] is False
            for k in (
                "scannerExecution",
                "packageExecution",
                "livePackage",
                "packageReady",
                "releaseAuthorized",
                "signing",
                "installation",
                "submission",
                "invocationAuthorized",
                "uploadAuthorized",
                "newSkipAuthorized",
            )
        ),
        "PREFLIGHT_RESULT",
    )
    PHASE = "shipping-source"
    shipping = observe_shipping(
        modules["flitz_clean_shipping_closure"],
        workspace,
        repo,
        fmt,
        width,
        head,
        doc["current"]["tree"],
        source,
        doc,
        route,
    )
    PHASE = "repeat"
    need(all(held(workspace / p, len(v[0]), v[2], source=True) == v for p, v in source.items()), "SOURCE_REPEAT")
    need(all(held(p, len(v[0]), v[2]) == v for p, v in fixture_marks.items()), "PRIVATE_FIXTURE_REPEAT")
    guard.clean()
    archive.repeat()
    need(
        protected_runtime() == stock
        and held(event_path, 2 * MIB) == (event_raw, event_stamp, event_pin)
        and held(gitdir / "config", 16384) == (config_raw, config_stamp, config_pin)
        and normalize({k: os.environ.get(k, "") for k in FIELDS}, provider) == e
        and not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        )
        and not os.listdir(home)
        and not os.listdir(tmp),
        "FINAL_REPEAT",
    )
    return {
        "schema": "flitz-store-preflight-hosted-source/1",
        "state": "SOURCE_PREFLIGHT_OBSERVED",
        "repository": repo,
        "objectFormat": fmt,
        "head": head,
        "tree": doc["current"]["tree"],
        "event": e["event"],
        "run": e["run"],
        "attempt": 1,
        "eventSHA256": event_pin[1],
        "normalizedEventSHA256": digest(event_bytes),
        "nativeRelationSHA256": digest(relation_raw),
        "sourceSHA256": digest(source_raw),
        "tests": count,
        "comparison": relation["comparison"],
        "changedRows": relation["routeIntent"]["changedRows"],
        "sourceRepeat": True,
        "stockRepeat": True,
        "nativeCommands": len(records),
        "graph": "UNASSESSED",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "existingMethodRetained": True,
        "kernelEgress": "UNASSESSED",
        "gitTransportRequested": "NO",
        "sourceModelTests": "OBSERVED",
        "storeCertification": "UNASSESSED",
        "packageReady": False,
        "protectedStockFiles": len(stock),
        "protectedStockBytes": sum(row[0][6] for row in stock.values()),
        "protectedStockSHA256": digest(
            json.dumps(stock, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
        ),
        "staticImports": len(archive.modules),
        "sourceArchiveBytes": len(archive.raw),
        "sourceArchiveSHA256": digest(archive.raw),
        "auditRegistration": guard.probes,
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "packageExecution": False,
        "install": False,
        "sign": False,
        "submit": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        **shipping,
    }
