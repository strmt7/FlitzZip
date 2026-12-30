#!/usr/bin/env python3
"""Original isolated hosted engineering graph receipt. No product or Store route."""

from __future__ import annotations

import hashlib
import json
import os
import re
import resource
import selectors
import shlex
import stat
import struct
import subprocess
import sys
import time
from pathlib import Path

# Exact private graph source preregistration. Rebind only measured selected source.
DATA = json.loads(
    r"""{
  "roles": [
    [
      "clean_product/flzip_raw_multi.cpp",
      [
        15362,
        "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
        "246d2652aab1e5f1a209ce678f647595d4a6f3e8",
        "9d557de3b6bf542e33844526a5610e513a2976e7a23a1875ff621774e0d7633c"
      ]
    ],
    [
      "clean_product/flzip_raw_multi.hpp",
      [
        2451,
        "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
        "a084e48f5dace8510504e98f32ebc8ebde205bac",
        "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7"
      ]
    ],
    [
      "clean_product_create/flzip_raw_create.cpp",
      [
        2195,
        "f758e1873c906c23d2cfef1180876f7e90e9a60ad3cde0bb3fc6eccf0e1d91cd",
        "44b6a647e5f5d4cb1dc066c627769e2180c5c91e",
        "a92ec03b0d352131e691536b107584e678d7c0704ab2d5fd2baed6f53d27f567"
      ]
    ],
    [
      "clean_product_create/flzip_raw_create.hpp",
      [
        8078,
        "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3",
        "017421fae232ea366bf83e86622f02f91c54fdae",
        "9e986a0106e4729d9f06e8ffffadce984f6bb0217ca93e7c9feab489a96048bc"
      ]
    ],
    [
      "clean_product_create/flzip_raw_create_controller.hpp",
      [
        20703,
        "951ce679e74d1311b5c12d0e136ade23a825b9dc8d77d63f45f7d53f98bcf6d8",
        "d64deca6bf7e5a16d276f685e268c0e352ca177e",
        "3b2c00088031930b3bd3891f98573ac2fb85b532f79bcf1141d2bef49e2e050e"
      ]
    ],
    [
      "clean_product_user_root/CMakeLists.txt",
      [
        24080,
        "d01b3bd7d069d30f134f733b416c8b25d65bdf1d60067cd1f147a281cabf18a4",
        "e07eac272a6b5388c230016b3882e825eba8004c",
        "e1f60172e45becd62831f872b8e6ddd00fd4ea3173ea2d1592bb422881cce84b"
      ]
    ],
    [
      "clean_product_user_root/README.md",
      [
        7404,
        "57e60eeba7ba1ae83eed618727fb4486771214de9cd24a6242ee2404e2d82406",
        "d2646ab8cf4832e122ca3e990e7f9fd9695417cd",
        "2421ee2d07dc03292fd1ea59f62229ff6223ab0149455c34e2ce63adf8ee95ab"
      ]
    ],
    [
      "clean_product_user_root/flzip_clean_cli.cpp",
      [
        25431,
        "0c668e7b614c1ff6954c7c3d85bc9100fbb01950513aa46be97ee2e64d82e220",
        "5524f83a38a66fc3e053fbcb695f64dd70337406",
        "bc70f86873fbc5a6b0353906025791b592ba6b8b67607fb0103c7c86948569f6"
      ]
    ],
    [
      "clean_product_user_root/flzip_clean_cli.hpp",
      [
        9659,
        "edb5d5fb68091f94f7d6ae178a7b989c67bfa85de7cbefe42b2e37e3d3df4d78",
        "051969d1cfecfd04a5a14fd2ed4551718b2be511",
        "63295841b24210ca7cf5d375183b7aac65e2789f396789304375ba5b7167f79f"
      ]
    ],
    [
      "clean_product_user_root/flzip_clean_cli_contract.cpp",
      [
        114901,
        "30cfa14fa8577d6ec5addc1b548e6f7d6fb096153b53affff5fa662a2a7a546c",
        "2e6640b92ef666dacefd44cc69742106ac6df6c2",
        "346cba05f223aa6d022e4327254360109eb7166fdea49276fa3d64955e2fa5c2"
      ]
    ],
    [
      "clean_product_user_root/flzip_complete_archive_hash_contract.cpp",
      [
        7096,
        "1d38071c8576a37084e6ca81773e1362f7f2f967978bc1769750f53b38d7aeb2",
        "393642a2a6f6834c4b59eee5b4c4b7f1c4919998",
        "2fa45b774a6d6bcbb79a12c1e2dc941e28eb36a71d0be92ead6116e306727a46"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_create_handoff.cpp",
      [
        23916,
        "ee47a2ecd486124a126f8c431541605ee2bfa9b90b0f61924455ede8dfd30bcb",
        "e8a73a8bb6c0ac1231b44590de42583965dc3a4d",
        "a77aa636cfd16a1919f0d2e8119bc304dbaec9979bcb7148760e787f15cf79cf"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_create_handoff.hpp",
      [
        8899,
        "548283c29159d051b0601e9b215847dd155a17faa60211066d5b4c4b29527343",
        "9aebf940a1ccd660b729d696e390e040df123c33",
        "b7fe8c21ca74c12a6d7c89d029978539fae7ca3f78e33ca848d6746cfc0d90e5"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_create_handoff_contract.cpp",
      [
        62782,
        "319fbe7fa4a8b49351ff3140ec2d7d323d8afb336aa10a4c632b555fb5dd1746",
        "0c52a5ecc57a4b4b318b6267126df3ad5d33e425",
        "528c0dc717e41e83f1c48754561d52ad66869573fb6bb620d230937f77b73516"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_join_fixture.hpp",
      [
        38972,
        "61c02b53073564f42871930a66040958a418b7a3a0713745a3d7e3f1588abd29",
        "6d1ad1860b9eaf5c6247defd32335579d4fcc5b4",
        "5cb3652edec1a28c9ff3b1085b381e43a858077cdb878f4db6182706ed2d4496"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_join_records.cpp",
      [
        6539,
        "2c2b488ce2e983d5ab761163ad8957cb190d68d7654ce20f40589a2f9fa0c241",
        "645cc5c0f6e209acdfe36e47a0514e19cb8019de",
        "3d665f9bb69ba734d38aa40f98cfeb6ce8ce139b75bfe8d4cd42e535964e47d6"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_join_records.hpp",
      [
        3213,
        "5bdcc69ec83fac3d4fe494ca8714d6074a980a3939b18b6ff5e21c539ca3eea6",
        "ec9538544c8efe600e7b6243770da8402cbada53",
        "8fe51a42812e05413876fe080374f114057f1d15015d5627892acde1dca49b98"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_join_records_contract.cpp",
      [
        13636,
        "b0f2d03432b4efa54c8d8ab63cc95c70b20991dfdf671f5f0a981ac0f27bcb5b",
        "f4a3f341370bd51a3ed438e02e4590bf2ba6b602",
        "427fb9999f0431c7f1baa2eb908ecda6d969665cd91a3cbc30a42f1eb1da709a"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_native_adapter_backend.cpp",
      [
        43833,
        "74db91f437239376c2d80e1d5ed1fb171e1b20a85e2f07fe1e6468f584988ed4",
        "e735ab806d963e8ffe0e02f987f3647dd3d6fe76",
        "1c7ce8c5a888218a9118783eb25d9ea81fc7d294660d1e90e1698eeb21282d88"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
      [
        12929,
        "cf0f060cb3fb89b6a3aa975fc5b2bc18061efc19870f5fddff443c27dd7b07e4",
        "fb6ba543cf461a6c000dd13698c57d93bb66cd0c",
        "97cc52b021e330c752c7ee57f847b34278b6c87c18045bffd6d71ffa8c0a74cb"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_native_adapter_backend_contract.cpp",
      [
        43845,
        "897e4b7a8c68af78036198d3226dabbbba95130e0623f5fdc71531b6b68838d5",
        "5677daf0fb1f823244b7ae66ae830d081ebd6e16",
        "6bedeb2be4e8812ba00a6c895c971b796ee04a3debdd6ae973220c250321116d"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
      [
        30088,
        "91598c7cc44877643e1b31d22d90a17a11a79de6f1a8ac1745c7f56dd6a92570",
        "319aecd4fc8bb6481329665949c6a6568589b788",
        "f74adb3fc810130b77062196cd9e85d86440b6d2ecde7a7b6f35730efe98fa5c"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
      [
        10633,
        "5116ac22663b4fe6fc6e180b46d8c45066c3b46e77e7495f9253fd0b7d00133b",
        "489e153207dd8790ef905b05bd39a0c5681c5e43",
        "4c171454ff9fe6a6a4a170ae5f8986ec7ac47fef9752bb9bb23f779302590925"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_native_adapter_records_contract.cpp",
      [
        49106,
        "c277af37c3cc67f4ec02f0a3d37e169bdf5ac1de2767ac8f91bd1a5692665b97",
        "9a8199b7730dc105e1a16725a00518fe5b103351",
        "ef89753805f3e1408d690f94d34a34ab95519e014597d3aa2df5e0dafb4dbca3"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_output_stage.cpp",
      [
        27304,
        "977cdeb7b11c6b6d23e9805ba0d1b8ca5a523af273b5d9a7a0b0e1ae0c15d033",
        "07aa24215cd9b4b607f931586bc8aa8df6bb4d03",
        "664512dd05c741c145956873ad1df1f36952dcd684d30a4db8fe274fdd810497"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_output_stage.hpp",
      [
        10758,
        "57ac8c0754c25b6302f667da6d238146283beb64f0c9aca9e4fe7d438d212e29",
        "c32273df496bd23d9e1bc8d247b02ee4f8c80a66",
        "7bcc86071fbd5d8328f0d597ed8342cb6e06425b210c671dfd2619c0465e5641"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_output_stage_contract.cpp",
      [
        45577,
        "aaf7abbfe59d1ef35f39b781814128d0e02557e9b2c8d1283d807ccdcf60480d",
        "401ece848a620a452ab8ebe946c62515d5c78b4d",
        "c6d9cfa4a51b588a3deaa3d414d40d3e332b4984c0433f21f1c479bd21b5f902"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot.cpp",
      [
        29915,
        "054d8e92c730fdee7a6c445066166f6dafc5bb0f1b826078dcf8e8da84abebaf",
        "3d519e2e773ba592c3f1bb6738603011e8a01463",
        "4df19b3753b129a03286ba08542b347932a4d77b729034ca8c293dc813f5f66c"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot.hpp",
      [
        16277,
        "3f071a72e8c9c1d503b04a259d01a3445e767bd7c568dcd04f47a5478c8d104d",
        "7209b50fe5414400e01f33bb54480012c8951b04",
        "225dc14576ab6772d3d5b1b737485d9e464f5bf97164548e510ae250abc24742"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_contract.cpp",
      [
        26208,
        "66a5fec8f23a64fdca6dcc56f327ba35b088de350da7918a8dc7a9466185b013",
        "0647ba5e8a586f23e6c793559353ae62fb4e3d73",
        "9bfc83412c4d6622ac9100ab7e692172690204e296859a5f19c02a67ee2b360d"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.cpp",
      [
        31855,
        "933e2e5c5cb0362c6b5f19c6413305f991b5be4567d749502b8d53f35f55abd9",
        "2256a0d0787cd8150df4797c30fa6e7d593bcf1d",
        "a74a46ec749e5404da2126fbda449571f06525ffe0489ba6678cd92dbc1e9f77"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp",
      [
        569,
        "867aa3f9b66e285088bfa4a31567755de782bf7fb66ba834db5152df3e4fb0b1",
        "09efa8913d05f9772641c8b286fa14fda332c5b1",
        "20bb327997383cad0bb0dc1a67791c2938608fc61fdf4c6055f441f806ecb6a1"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.cpp",
      [
        123531,
        "66c11c8e2887787ec34055ef07f51fdf0e4313add426f8166636dc8e381d347d",
        "3f0d33cd24dc02a27d7f649738652af7ac448fcb",
        "556934c8618d1bb93149bbf32e70267e211a986ec4954a1305399095b4641211"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp",
      [
        647,
        "19d4bba7384613dddf278573f880d20f555ef425c666b48f29be9486b47954f2",
        "7e2e312bfb735ad83d6ca601e858c05a5a732b6c",
        "2d3afa917fa3af651d422c004c76cec525a7a71835ca0f6612b951754cdacaaa"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.cpp",
      [
        49568,
        "7a07616654f6e61881610c6622080e2c1d0ae31bc58b64e7ad83f32571aa7dea",
        "8d2df326831ea3db55c05b7348458b588f185721",
        "9bdcd582a19c2ae53c16e804ccd8bb6b0ae5a75131a689acf8f3d46bb0211867"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp",
      [
        618,
        "3f46ef3cab0baae36f224f6af69f5bd07fc3933d49e200504f0e467c35daa62c",
        "ff57a2643a9fd1253d9c71427a37d1fb2af978ec",
        "74e6843331d3efb570b3b94bb1b5ac120e212d776bbb39330128abfbd85d5baa"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.cpp",
      [
        25065,
        "34c34f6165e422a910fcb8858facc470787d7c0a906785676fd954b4cf95a670",
        "234d6391b813982194435c82f735c37dc35e5f42",
        "3bddb9779919669d6eec7668b0cb68c5b04f74e8308448c03ef4a5da68357699"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp",
      [
        654,
        "f0e34fb66da30f97e4188138f97a638ddc7d1dac1337d0fdd7feaa1dd5e97e1f",
        "036d7be51a83a5b8baac375a6c4c019760196fa6",
        "e3c63c2b90a95d110e447f266de05d0212f3e0cf7d1a1284873e62a02ce0713b"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_source_borrow.cpp",
      [
        18032,
        "93ed5c1520fa8fe997090c3feee29c43ebfffc306ec861fca5a55869020a29ad",
        "e9068adb04a59bc9f4d41590a9e37a8800236ea9",
        "09903ea86c84adc09815c833232d413e490037b2af596a3d606581a192338fa1"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_source_borrow.hpp",
      [
        4822,
        "1e4174d449f897646e233c757c165b3038b0acc3235e4c1dcfbbf675afe311aa",
        "1e64801b0f74d096a3b091aa7c7fa0e802323a9c",
        "0de4cfdfbd3b5d358ca87199d35dbb681ed9af764178bb26f4d62c09f55283c2"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_source_borrow_contract.cpp",
      [
        30675,
        "ce5a14a49ce111471a6cabf8febe4b7cae581041c2feb390ce0cea2accf0c9d3",
        "a0fcc1c8a6cec26ae4c32131fde799a086dee9aa",
        "393900c350c0b1e52ccd9a7178220411729d7a8af633ebdd74349fee288b00b8"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_source_roster_contract.cpp",
      [
        94510,
        "c532a10d0d0f2d04a78e77df321c463e59b6ad2dd240fa92f6a4550206c3edd9",
        "6fd84ec061e3d1fb5e4058a0e0620a60fc51358f",
        "28a222ed048e7eb0ec2f09cdb1a76dba960f4723ed4bc20567e93eec8db16c5f"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_win32_records.cpp",
      [
        11019,
        "d0796165a6359e3cfeec7b9099fc27d23f35c30c483af65cefdfa5831052ae8a",
        "a90e6e8c967dc258fcf4a3615192912fd3b3ccec",
        "363eeb4562419b5499d30d246afe26d9784eb16890462aad3d8dbfafb96f0600"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_win32_records.hpp",
      [
        2729,
        "835b58dc4266151ce3806c55b6e5d9ad67772733211bbfbc2d1b275644b2f256",
        "02d862b00ef4fa44d31076b0f7b63c674f04b239",
        "7537f9a36e2caca86264b046bdf5fc01fd5ef857f47253ca4aa9c7cb5477b2f2"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_win32_records_contract.cpp",
      [
        27641,
        "cb617a0b12244ef259fb250919d935c6073f25de720ce4f832dc7374cece6dab",
        "3b5e672431ca506d0c4abf282a9fe72a9426a1b3",
        "cc95eaa31b5760413872a345bd583f032a021f2b2b48178d8cb6875d6e86c185"
      ]
    ],
    [
      "tools/test_clean_user_root_graph_contract.py",
      [
        37725,
        "61332c6c24f1c589969f2afa256ee81917bf1dcef4b6a42dba8da0b7802361a8",
        "bee721992a87aa7f0b9eecdcde03e7acfadb8acd",
        "a70a3125d6f5d9d5d9661d42c091759ac6cbf6fec777496b59601e478a9dae53"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_archive_read_profile_contract.cpp",
      [
        18647,
        "18fb25bc321e16bd69c90be55c758cc1baca4cbe5b8775565020af02db37479c",
        "1945b69dcb628eae708d660f9470af966f9f1457",
        "15259d966047e1b1b6ff0169c5b57aeba9a3b85615f6d981ce60582bc1671a88"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_archive_reader.cpp",
      [
        30340,
        "d6acd7b31c0acf7b417276ed6f2dc264fead0086475f8b9daceb805881bc2de1",
        "5f54dd7a9a1b4d6eda8978ece12851c71a74525c",
        "ac5190677d4ea3347fb679194f98b10084ad4ebbda9af14aefad68e3611f8f68"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_archive_reader.hpp",
      [
        6279,
        "f9b9dae0cbfc765c3ed0a658ee31f3246ce3fde123a58217600115936fed32d8",
        "bf38a40d95d92a2cdb52c110b0095b0e8b763ed7",
        "58af9b949d6dba3d7bd5a60ec05d0c1c8b3c1547a9abbf3ac3f43888f7b962c1"
      ]
    ],
    [
      "clean_product_user_root/flzip_user_root_archive_reader_contract.cpp",
      [
        38032,
        "a1ad0cad8178b6c603cc43f8d4802eaa42b37244d9dd5b5492e8de74840fcd29",
        "6d6a39e548166ca0ff6a3a1b3b92096f43bc5e25",
        "b8f9cbed8582f21bb2c79e7f634cccba9a2847abe6066722f8e2a1bf50356224"
      ]
    ]
  ],
  "targets": {
    "flitzzip_clean_user_root_snapshot": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_snapshot.cpp",
        "clean_product_user_root/flzip_user_root_snapshot.hpp"
      ],
      "dependencies": []
    },
    "flitzzip_clean_user_root_win32_records": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_win32_records.cpp",
        "clean_product_user_root/flzip_user_root_win32_records.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_snapshot"
      ]
    },
    "flitzzip_clean_user_root_native_records": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
        "clean_product_user_root/flzip_user_root_native_adapter_records.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_win32_records"
      ]
    },
    "flitzzip_clean_user_root_session": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_native_adapter_backend.cpp",
        "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_native_records"
      ]
    },
    "flitzzip_clean_user_root_source_borrow": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_source_borrow.cpp",
        "clean_product_user_root/flzip_user_root_source_borrow.hpp",
        "clean_product_create/flzip_raw_create.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_session"
      ]
    },
    "flitzzip_clean_user_root_output_stage": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_output_stage.cpp",
        "clean_product_user_root/flzip_user_root_output_stage.hpp",
        "clean_product_create/flzip_raw_create.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_native_records"
      ]
    },
    "flitzzip_clean_user_root_snapshot_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_snapshot_contract.cpp",
        "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.cpp",
        "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp",
        "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.cpp",
        "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp",
        "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.cpp",
        "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp",
        "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.cpp",
        "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_snapshot"
      ]
    },
    "flitzzip_clean_user_root_win32_records_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_win32_records_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_win32_records"
      ]
    },
    "flitzzip_clean_user_root_native_records_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_native_adapter_records_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_native_records"
      ]
    },
    "flitzzip_clean_user_root_session_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_native_adapter_backend_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_session"
      ]
    },
    "flitzzip_clean_user_root_source_borrow_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_source_borrow_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_source_borrow"
      ]
    },
    "flitzzip_clean_user_root_archive_hash_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_complete_archive_hash_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_native_records"
      ]
    },
    "flitzzip_clean_user_root_source_roster_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_source_roster_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_snapshot"
      ]
    },
    "flitzzip_clean_user_root_output_stage_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_output_stage_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_output_stage"
      ]
    },
    "flitzzip_clean_cli_raw_model": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product/flzip_raw_multi.cpp",
        "clean_product/flzip_raw_multi.hpp"
      ],
      "dependencies": []
    },
    "flitzzip_clean_cli_dispatch": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_clean_cli.cpp",
        "clean_product_user_root/flzip_clean_cli.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_cli_raw_model",
        "flitzzip_clean_user_root_snapshot"
      ]
    },
    "flitzzip_clean_cli_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_clean_cli_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_cli_dispatch"
      ]
    },
    "flitzzip_clean_user_root_raw_create": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_create/flzip_raw_create.cpp",
        "clean_product_create/flzip_raw_create.hpp",
        "clean_product_create/flzip_raw_create_controller.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_cli_raw_model"
      ]
    },
    "flitzzip_clean_user_root_join_records": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_join_records.cpp",
        "clean_product_user_root/flzip_user_root_join_records.hpp",
        "clean_product_create/flzip_raw_create.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_native_records"
      ]
    },
    "flitzzip_clean_user_root_create_handoff": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_create_handoff.cpp",
        "clean_product_user_root/flzip_user_root_create_handoff.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_source_borrow",
        "flitzzip_clean_user_root_output_stage",
        "flitzzip_clean_user_root_join_records",
        "flitzzip_clean_user_root_raw_create"
      ]
    },
    "flitzzip_clean_user_root_join_records_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_join_records_contract.cpp",
        "clean_product_user_root/flzip_user_root_join_fixture.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_join_records"
      ]
    },
    "flitzzip_clean_user_root_create_handoff_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_create_handoff_contract.cpp",
        "clean_product_user_root/flzip_user_root_join_fixture.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_create_handoff"
      ]
    },
    "flitzzip_clean_user_root_archive_reader": {
      "type": "STATIC_LIBRARY",
      "sources": [
        "clean_product_user_root/flzip_user_root_archive_reader.cpp",
        "clean_product_user_root/flzip_user_root_archive_reader.hpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_native_records",
        "flitzzip_clean_cli_dispatch"
      ]
    },
    "flitzzip_clean_user_root_archive_read_profile_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_archive_read_profile_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_native_records",
        "flitzzip_clean_cli_dispatch"
      ]
    },
    "flitzzip_clean_user_root_archive_reader_contract": {
      "type": "EXECUTABLE",
      "sources": [
        "clean_product_user_root/flzip_user_root_archive_reader_contract.cpp"
      ],
      "dependencies": [
        "flitzzip_clean_user_root_archive_reader"
      ]
    }
  },
  "tests": [
    [
      "clean_user_root_snapshot_contract",
      "flitzzip_clean_user_root_snapshot_contract"
    ],
    [
      "clean_user_root_win32_records_contract",
      "flitzzip_clean_user_root_win32_records_contract"
    ],
    [
      "clean_user_root_native_records_contract",
      "flitzzip_clean_user_root_native_records_contract"
    ],
    [
      "clean_user_root_session_contract",
      "flitzzip_clean_user_root_session_contract"
    ],
    [
      "clean_user_root_source_borrow_contract",
      "flitzzip_clean_user_root_source_borrow_contract"
    ],
    [
      "clean_user_root_archive_hash_contract",
      "flitzzip_clean_user_root_archive_hash_contract"
    ],
    [
      "clean_user_root_source_roster_contract",
      "flitzzip_clean_user_root_source_roster_contract"
    ],
    [
      "clean_user_root_output_stage_contract",
      "flitzzip_clean_user_root_output_stage_contract"
    ],
    [
      "clean_cli_contract",
      "flitzzip_clean_cli_contract"
    ],
    [
      "clean_user_root_join_records_contract",
      "flitzzip_clean_user_root_join_records_contract"
    ],
    [
      "clean_user_root_create_handoff_contract",
      "flitzzip_clean_user_root_create_handoff_contract"
    ],
    [
      "clean_user_root_archive_read_profile_contract",
      "flitzzip_clean_user_root_archive_read_profile_contract"
    ],
    [
      "clean_user_root_archive_reader_contract",
      "flitzzip_clean_user_root_archive_reader_contract"
    ]
  ],
  "expected": {
"""
    '    "clean_user_root_snapshot_contract": "clean_user_root_neutral lexical_positive=8 '
    "lexical_refused=47 snapshots=9 traces=28 boundary=9 max_owners=545 max_calls=3808 "
    'max_reads=766 max_poll=3809 checks=4685709 native=0 writes=0\\n",\n'
    '    "clean_user_root_win32_records_contract": "ZIP_USER_ROOT_NATIVE_RECORDS_PURE '
    "stream=28 unnamed=5 none=3 stream_refused=20 acl=44 private=7 acl_refused=37 open=17 "
    "held=1 absent=2 unknown=14 checks=236 native=NOT_RUN user_data=NOT_READ "
    'output=NOT_WRITTEN\\n",\n'
    '    "clean_cli_contract": "ZIP_CLEAN_CLI_BASIC_R0 grammar=60 wires=4 mutations=7 '
    "lifecycle=18 borrowUnknown=4 priorChecks=41066 basicGrammar=84/21/63 basicTerminals=33 "
    'basicStop=3 checks=42094 native=NOT_RUN user=NOT_READ output=NOT_RUN\\n",\n'
    '    "clean_user_root_native_records_contract": '
    '"ZIP_USER_ROOT_NATIVE_ADAPTER_RECORDS_R0 mapping=13 requests=9 open=12 mark=58 '
    "token=19 query=12 read=12 hash=12/4 supplement=7/4/3 checks=119049 native=NOT_RUN "
    'user=NOT_READ output=NOT_RUN\\n",\n'
    '    "clean_user_root_session_contract": "ZIP_USER_ROOT_NATIVE_ADAPTER_SESSION_R0 '
    'original=23 late=17 checks=75164 native=NOT_RUN user=NOT_READ output=NOT_RUN\\n",\n'
    '    "clean_user_root_source_borrow_contract": "ZIP_USER_ROOT_SOURCE_BORROW_R0 cases=21 '
    "positive=2 logical=ONLY cap=132358 hashCap=32912 checks=95657 native=NOT_RUN "
    "output=NOT_RUN\\nZIP_SOURCE_ONLY_RETAINED_BORROW_R0 cases=3 positive=2 unknown=1 "
    "destinationCallbacks=0 fileOwners=5 rawOnlyToken=1 checks=18670 native=NOT_RUN "
    'output=NOT_RUN\\n",\n'
    '    "clean_user_root_archive_hash_contract": "ZIP_COMPLETE_ARCHIVE_HASH_R0 vectors=18 '
    "archive_runs=36 old_runs=14 old_cap_refusals=4 state=19 checks=14268 native=NOT_RUN "
    'user=NOT_READ output=NOT_RUN\\n",\n'
    '    "clean_user_root_source_roster_contract": "ZIP_SOURCE_ONLY_RETAINED_ROSTER_R0 '
    "positive=6 old=7 sameRootRefusal=1 priorRefusal=7 lifecycle=6 destinationCallbacks=0 "
    'maxNodes=529 maxNormal=3759 checks=37676 native=NOT_RUN output=NOT_RUN\\n",\n'
    '    "clean_user_root_output_stage_contract": "ZIP_OUTPUT_STAGE_BRIDGE_R0 positive=5 '
    "unknown=52 known=12 cleanup=10 directed=39 checks=4346 native=NOT_RUN user=NOT_READ "
    'output=NOT_RUN\\n",\n'
    '    "clean_user_root_join_records_contract": "ZIP_SOURCE_OUTPUT_JOIN_RECORDS_R0 PASS '
    'positive=6 sameRootRefusal=1 witness=16 stageProbe=9 token=15 checks=709\\n",\n'
    '    "clean_user_root_create_handoff_contract": "ZIP_SOURCE_OUTPUT_HANDOFF_R0 PASS '
    'positive=6 directed=43 checks=5965343 native=NO user=NO actual_output=NO\\n",\n'
    '    "clean_user_root_archive_read_profile_contract": "ZIP_CLEAN_ARCHIVE_PROFILE_R0 PASS '
    'path=15 mark=10+8 read=11 receipt=8 checks=169 native=NO user=NO output=NO\\n",\n'
    '    "clean_user_root_archive_reader_contract": "ZIP_REAL_READONLY_ARCHIVE_READER_R0d PASS '
    "cases=39 normal=9923 cleanup=86 traceBytes=20018 maxNormal=3410 native=NO user=NO "
    'output=NO\\n"\n'
    r"""  },
  "tools": [
    [
      "CMAKE",
      "/usr/local/bin/cmake",
      [
        "--version"
      ],
      "cmake version 3.31.6"
    ],
    [
      "CTEST",
      "/usr/local/bin/ctest",
      [
        "--version"
      ],
      "ctest version 3.31.6"
    ],
    [
      "NINJA",
      "/usr/local/bin/ninja",
      [
        "--version"
      ],
      "1.13.2"
    ],
    [
      "CXX",
      "/usr/bin/x86_64-linux-gnu-g++-14",
      [
        "-dumpfullversion",
        "-dumpversion"
      ],
      "14.2.0"
    ],
    [
      "LINKER",
      "/usr/bin/x86_64-linux-gnu-ld.bfd",
      [
        "--version"
      ],
      "GNU ld (GNU Binutils for Ubuntu) 2.42"
    ],
    [
      "AR",
      "/usr/bin/x86_64-linux-gnu-ar",
      [
        "--version"
      ],
      "GNU ar (GNU Binutils for Ubuntu) 2.42"
    ],
    [
      "RANLIB",
      "/usr/bin/x86_64-linux-gnu-ranlib",
      [
        "--version"
      ],
      "GNU ranlib (GNU Binutils for Ubuntu) 2.42"
    ],
    [
      "AS",
      "/usr/bin/x86_64-linux-gnu-as",
      [
        "--version"
      ],
      "GNU assembler (GNU Binutils for Ubuntu) 2.42"
    ]
  ]
}"""
)
ROLE_PINS = dict(DATA["roles"])
TARGETS = DATA["targets"]
TESTS = dict(DATA["tests"])
EXPECTED = DATA["expected"]
TOOLS = {name: (path, args, version) for name, path, args, version in DATA["tools"]}
SOURCE = Path("/home/runner/work/FlitzZip/FlitzZip")
TEMP = Path("/home/runner/work/_temp")
ACTOR = "tools/ci/flitzzip_clean_user_root_hosted.py"
WORKFLOW = ".github/workflows/flitzzip-clean-user-root-hosted-engineering.yml"
IMAGE = "20261129.29.1"
IMAGE_OS_ENV = "ImageOS"
IMAGE_VERSION_ENV = "ImageVersion"
ZERO = "0" * 40
OPTION = "FLITZZIP_BUILD_CLEAN_USER_ROOT_SESSION"
FLAGS = {"-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Wconversion", "-Wsign-conversion", "-Wshadow", "-std=c++20"}
INCLUDES = {str(SOURCE / p) for p in ("clean_product", "clean_product_create", "clean_product_user_root")}
MAX_STREAM = 16 * 1024 * 1024
MAX_META = 8 * 1024 * 1024
MAX_STOCK = 128 * 1024 * 1024
MAX_STOCK_TOTAL = 512 * 1024 * 1024
MAX_ARTIFACT = 128 * 1024 * 1024
MAX_ARTIFACT_TOTAL = 512 * 1024 * 1024
MAX_CHILDREN = 15
ACTIVE = []
OWNERS = []
QUERY_OWNERS = []
GENERATED = {}
HELD_OUTPUTS = {}
CHARGED = {"stock": 0, "artifact": 0}
CHILDREN = 0


class Hold(Exception):
    """Finite gate category only; never raw path, command or body."""


class Unknown(Exception):
    """Unretired child/reader/descriptor: no successor."""


def need(ok, code):
    if not ok:
        raise Hold(code)


def digest(body):
    return hashlib.sha256(body).hexdigest()


def blob_pins(body):
    frame = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    return [len(body), digest(body), hashlib.sha1(frame, usedforsecurity=False).hexdigest(), digest(frame)]


def path_mark(st):
    return (
        st.st_dev,
        st.st_ino,
        st.st_mode,
        st.st_nlink,
        st.st_uid,
        st.st_gid,
        st.st_size,
        st.st_mtime_ns,
        st.st_ctime_ns,
    )


def canonical_text(path):
    return path.is_absolute() and ".." not in path.parts and str(path) == os.path.normpath(path)


def chain(path, owner):
    need(canonical_text(path), "PATH")
    result = []
    for p in reversed(path.parents):
        st = os.lstat(p)
        need(
            stat.S_ISDIR(st.st_mode) and not st.st_mode & 0o022 and st.st_uid in owner and p.resolve() == p, "ANCESTOR"
        )
        result.append((p, path_mark(st)))
    return result


def charge_extent(total, extent, cap, aggregate, allow_empty=False):
    need(
        type(total) is int
        and type(extent) is int
        and 0 <= total <= aggregate
        and (0 if allow_empty else 1) <= extent <= cap
        and extent <= aggregate - total,
        "RETAINED_EXTENT",
    )
    return total + extent


def generated_baseline_admitted(base, files, dirs):
    return not base.intersection(files | dirs)


class GeneratedRoot:
    """Only the fixed private build root may change its known output roster."""

    def __init__(self, path, ready):
        self.path = path
        self.mark = path_mark(os.lstat(path))
        need(stat.S_ISDIR(self.mark[2]) and self.mark[4] == os.getuid() and not self.mark[2] & 0o022, "GENERATED_ROOT")
        self.base = set(os.listdir(path))
        need(len(self.base) <= 128 and path.resolve() == path, "GENERATED_ROOT")
        self.files = {".ninja_log", ".ninja_deps"}
        if ready:
            self.files.update("lib" + t + ".a" if d["type"] == "STATIC_LIBRARY" else t for t, d in TARGETS.items())
        self.dirs = {"Testing"}
        # Every selected fixed output must be new (including optional CTest Testing directory).
        need(generated_baseline_admitted(self.base, self.files, self.dirs), "GENERATED_PREEXISTING")

    def repeat(self):
        m = path_mark(os.lstat(self.path))
        names = set(os.listdir(self.path))
        added = names - self.base
        need(
            m[:3] == self.mark[:3]
            and m[4:6] == self.mark[4:6]
            and self.path.resolve() == self.path
            and len(names) <= 256
            and self.base <= names
            and added <= self.files | self.dirs
            and m[3] == self.mark[3] + len(added & self.dirs),
            "GENERATED_ROOT_REPEAT",
        )
        for name in sorted(added):
            p = self.path / name
            st = os.lstat(p)
            need(st.st_uid == os.getuid() and not st.st_mode & 0o6022 and p.resolve() == p, "GENERATED_ENTRY")
            need(
                stat.S_ISDIR(st.st_mode) if name in self.dirs else stat.S_ISREG(st.st_mode) and st.st_nlink == 1,
                "GENERATED_ENTRY_TYPE",
            )


class Body:
    def __init__(self, path, cap, owner, expected=None, budget=None, allow_empty=False, leaf_owner=None):
        self.path = path
        self.chain = chain(path, owner)
        st = os.lstat(path)
        need(
            stat.S_ISREG(st.st_mode)
            and st.st_nlink == 1
            and not st.st_mode & 0o6022
            and st.st_uid in owner
            and (leaf_owner is None or st.st_uid == leaf_owner)
            and path.resolve() == path
            and (0 if allow_empty else 1) <= st.st_size <= cap,
            "LEAF",
        )
        self.mark = path_mark(st)
        self.fd = None
        self.raw = None
        if budget is not None:
            aggregate = MAX_STOCK_TOTAL if budget == "stock" else MAX_ARTIFACT_TOTAL
            CHARGED[budget] = charge_extent(CHARGED[budget], st.st_size, cap, aggregate, allow_empty)
        # Reserve before open; any acquisition uncertainty leaves this record and prior owners held.
        OWNERS.append(self)
        try:
            self.fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
        except BaseException as exc:
            raise Unknown("OPEN") from exc
        self.raw = self.read()
        if expected is not None:
            need(blob_pins(self.raw) == expected, "SOURCE_PIN")

    def read(self):
        try:
            need(
                self.fd is not None
                and path_mark(os.fstat(self.fd)) == self.mark
                and path_mark(os.lstat(self.path)) == self.mark,
                "MARK",
            )
            for p, m in self.chain:
                if p in GENERATED:
                    GENERATED[p].repeat()
                else:
                    need(path_mark(os.lstat(p)) == m, "CHAIN_REPEAT")
            length = self.mark[6]
            os.lseek(self.fd, 0, os.SEEK_SET)
            data = bytearray()
            while len(data) < length:
                part = os.read(self.fd, min(65536, length - len(data)))
                need(bool(part), "EARLY_EOF")
                data.extend(part)
            need(
                os.read(self.fd, 1) == b""
                and path_mark(os.fstat(self.fd)) == self.mark
                and path_mark(os.lstat(self.path)) == self.mark,
                "EOF",
            )
            for p, m in self.chain:
                if p in GENERATED:
                    GENERATED[p].repeat()
                else:
                    need(path_mark(os.lstat(p)) == m, "CHAIN_REPEAT")
            return bytes(data)
        except BaseException as exc:
            raise Unknown("READ_OR_MARK") from exc

    def repeat(self):
        if self.read() != self.raw:
            raise Unknown("BODY_REPEAT")

    def close(self):
        self.repeat()
        try:
            os.close(self.fd)
        except BaseException as exc:
            raise Unknown("CLOSE") from exc
        self.fd = None


def repeat_all():
    if ACTIVE or QUERY_OWNERS:
        raise Unknown("OWNER_ACTIVE")
    for item in OWNERS:
        if item.fd is not None:
            item.repeat()


def close_all():
    if ACTIVE or QUERY_OWNERS:
        raise Unknown("OWNER_ACTIVE")
    for item in reversed(OWNERS):
        if item.fd is not None:
            item.close()


def unique_json(raw):
    need(len(raw) <= MAX_META, "JSON_EXTENT")

    def pairs(items):
        result = {}
        for key, value in items:
            need(key not in result, "JSON_DUPLICATE")
            result[key] = value
        return result

    try:
        return json.loads(
            raw, object_pairs_hook=pairs, parse_constant=lambda _: (_ for _ in ()).throw(Hold("JSON_CONSTANT"))
        )
    except (ValueError, UnicodeError, RecursionError) as exc:
        raise Hold("JSON") from exc


def read_output(path, cap=MAX_META):
    if path in HELD_OUTPUTS:
        owner = HELD_OUTPUTS[path]
        need(len(owner.raw) <= cap, "OUTPUT_CAP")
        owner.repeat()
        return owner.raw
    # Short-lived generated metadata: same-held exact bytes, never close on unknown.
    owner = Body(path, cap, {0, os.getuid()}, allow_empty=True, leaf_owner=os.getuid())
    owner.close()
    OWNERS.remove(owner)
    return owner.raw


def hold_output(path, cap):
    need(path not in HELD_OUTPUTS, "OUTPUT_DUP")
    owner = Body(path, cap, {0, os.getuid()}, budget="artifact", leaf_owner=os.getuid())
    owner.repeat()
    HELD_OUTPUTS[path] = owner
    return owner.raw


def hold_controls(build, ready):
    need(build not in GENERATED, "CONTROL_DUP")
    GENERATED[build] = GeneratedRoot(build, ready)
    names = ["build.ninja", "CMakeFiles/rules.ninja", "CMakeCache.txt"]
    if ready:
        names += ["compile_commands.json", "CTestTestfile.cmake"]
    for name in names:
        hold_output(build / name, MAX_META)


def deadline_positive(end, now):
    return now < end


def remaining_deadline(end):
    now = time.monotonic()
    if not deadline_positive(end, now):
        raise Unknown("CHILD_TIMEOUT")
    return end - now


def direct(argv, cwd, env, seconds):
    global CHILDREN
    need(CHILDREN < MAX_CHILDREN and argv[0] in {v[0] for v in TOOLS.values()}, "DIRECT_AUTHORITY")
    repeat_all()
    CHILDREN += 1
    # Reserve the complete known role before any child or selector acquisition.
    owner = {"child": None, "selector": None, "stdout": None, "stderr": None}
    ACTIVE.append(owner)
    # Cooperative interval starts before acquisition; blocked calls retain external job wall bound.
    end = time.monotonic() + seconds
    try:
        remaining_deadline(end)
        child = subprocess.Popen(
            argv,
            cwd=cwd,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            close_fds=True,
            shell=False,
        )
        owner["child"] = child
        owner["stdout"] = child.stdout
        owner["stderr"] = child.stderr
        remaining_deadline(end)
        pick = selectors.DefaultSelector()
        owner["selector"] = pick
        remaining_deadline(end)
        bodies = {"out": bytearray(), "err": bytearray()}
        for key, stream in (("out", child.stdout), ("err", child.stderr)):
            remaining_deadline(end)
            os.set_blocking(stream.fileno(), False)
            remaining_deadline(end)
            pick.register(stream, selectors.EVENT_READ, key)
            remaining_deadline(end)
        while pick.get_map():
            remaining = remaining_deadline(end)
            events = pick.select(min(remaining, 1))
            remaining_deadline(end)
            for event, _ in events:
                remaining_deadline(end)
                part = os.read(event.fileobj.fileno(), 65536)
                remaining_deadline(end)
                if part:
                    if len(part) > MAX_STREAM - len(bodies[event.data]):
                        raise Unknown("CHILD_STREAM")
                    bodies[event.data].extend(part)
                else:
                    remaining_deadline(end)
                    pick.unregister(event.fileobj)
                    remaining_deadline(end)
                remaining_deadline(end)
        rc = child.wait(timeout=remaining_deadline(end))
        remaining_deadline(end)
        # Dual EOF and natural direct exit precede sequential known retirement.
        child.stdout.close()
        owner["stdout"] = None
        remaining_deadline(end)
        child.stderr.close()
        owner["stderr"] = None
        remaining_deadline(end)
        pick.close()
        owner["selector"] = None
        remaining_deadline(end)
    except Unknown:
        raise
    except BaseException as exc:
        # No close, forced signal, or next operation after an unknown ownership result.
        raise Unknown("CHILD_OWNERSHIP") from exc
    ACTIVE.remove(owner)
    # Standard admitted engineering tools own their children; not arbitrary process-tree authority.
    repeat_all()
    need(rc == 0, "CHILD_NONZERO")
    return bytes(bodies["out"]), bytes(bodies["err"])


def closure(name):
    result = set()
    for p in TARGETS[name]["dependencies"]:
        need(p in TARGETS and p != name, "GRAPH_DEP")
        result.add(p)
        result.update(closure(p))
    return result


def target_tus():
    return {p: name for name, t in TARGETS.items() for p in t["sources"] if p.endswith(".cpp")}


def source_arg(value):
    need(type(value) is str and "\0" not in value, "COMPILE_SOURCE")
    prefix = str(SOURCE) + "/"
    need(value.startswith(prefix) and value[len(prefix) :] in ROLE_PINS, "COMPILE_SOURCE_EXACT")
    return value[len(prefix) :]


def normalize_graph_source(value):
    # CMake File API: inside top-level source relative; outside exact absolute named role.
    need(type(value) is str and "\0" not in value, "GRAPH_SOURCE")
    if value.startswith("/"):
        return source_arg(value)
    role = "clean_product_user_root/" + value
    need(role in ROLE_PINS, "GRAPH_SOURCE_PATH")
    return role


def relative_build(value, build):
    need(type(value) is str and "\0" not in value, "BUILD_PATH")
    prefix = str(build) + "/"
    if value.startswith("/"):
        need(value.startswith(prefix), "BUILD_FOREIGN")
        value = value[len(prefix) :]
    need(all(x not in ("", ".", "..") for x in value.split("/")), "BUILD_TRAVERSE")
    return value


def target_includes(target):
    # Exact transitive PUBLIC include sets from the pinned CMakeLists.txt.
    p = "flitzzip_clean_user_root_"
    direct = {
        p + "snapshot": {"clean_product", "clean_product_user_root"},
        "flitzzip_clean_cli_raw_model": {"clean_product"},
        p + "source_borrow": {"clean_product_create"},
        p + "output_stage": {"clean_product_create"},
        p + "raw_create": {"clean_product_create"},
        p + "join_records": {"clean_product_create"},
    }
    names = set()
    for name in {target} | closure(target):
        names.update(direct.get(name, ()))
    return {str(SOURCE / name) for name in names}


def object_path(target, source):
    rel = (
        source.removeprefix("clean_product_user_root/")
        if source.startswith("clean_product_user_root/")
        else "__/" + source
    )
    return "CMakeFiles/" + target + ".dir/" + rel + ".o"


def compile_args(args, build, ninja=False):
    need(type(args) is list and args and args[0] == TOOLS["CXX"][0], "COMPILE_TOOL")
    seen_flags = set()
    seen_inc = set()
    opts = {}
    i = 1
    while i < len(args):
        a = args[i]
        if a in FLAGS:
            need(a not in seen_flags, "COMPILE_FLAG_DUP")
            seen_flags.add(a)
        elif a.startswith("-I") and len(a) > 2:
            q = a[2:]
            need(q in INCLUDES and q not in seen_inc, "COMPILE_INCLUDE")
            seen_inc.add(q)
        elif a in {"-o", "-c", "-MT", "-MF"}:
            need(a not in opts and i + 1 < len(args), "COMPILE_OPT")
            i += 1
            opts[a] = args[i]
        elif a == "-MD":
            need(a not in opts, "COMPILE_OPT")
            opts[a] = ""
        else:
            raise Hold("COMPILE_EXTRA")
        i += 1
    need(
        seen_flags == FLAGS and set(opts) == ({"-o", "-c", "-MD", "-MT", "-MF"} if ninja else {"-o", "-c"}),
        "COMPILE_SHAPE",
    )
    src = source_arg(opts["-c"])
    tus = target_tus()
    need(src in tus, "COMPILE_TU")
    target = tus[src]
    need(seen_inc == target_includes(target), "COMPILE_INCLUDE_SET")
    obj = object_path(target, src)
    need(relative_build(opts["-o"], build) == obj, "COMPILE_OBJECT")
    if ninja:
        need(
            relative_build(opts["-MT"], build) == obj and relative_build(opts["-MF"], build) == obj + ".d",
            "COMPILE_DEP",
        )
    return src, target, obj


def archive_path(target):
    return "lib" + target + ".a"


def split_command(line):
    need(type(line) is str and len(line) <= 32768 and all(ord(c) >= 32 for c in line), "COMMAND_TEXT")
    try:
        result = shlex.split(line, posix=True)
    except ValueError as exc:
        raise Hold("COMMAND_LEX") from exc
    need(
        result and all(";" not in x and "|" not in x and "$" not in x and "`" not in x for x in result), "COMMAND_META"
    )
    return result


def expected_objects(target):
    return {object_path(target, p) for p in TARGETS[target]["sources"] if p.endswith(".cpp")}


def ninja_commands(raw, build):
    text = raw.decode("ascii")
    lines = text.splitlines()
    need(len(lines) == 54, "NINJA_COMMAND_COUNT")
    compile_seen = set()
    archive_seen = set()
    link_seen = set()
    libs = {archive_path(t): t for t, d in TARGETS.items() if d["type"] == "STATIC_LIBRARY"}
    exes = {t for t, d in TARGETS.items() if d["type"] == "EXECUTABLE"}
    for line in lines:
        args = split_command(line)
        if args[0] == TOOLS["CXX"][0] and "-c" in args:
            src, _, _ = compile_args(args, build, True)
            need(src not in compile_seen, "NINJA_TU_DUP")
            compile_seen.add(src)
            continue
        chunks = [[]]
        for a in args:
            if a == "&&":
                need(bool(chunks[-1]), "NINJA_JOIN")
                chunks.append([])
            else:
                chunks[-1].append(a)
        need(bool(chunks[-1]), "NINJA_JOIN")
        if chunks and chunks[0] == [":"]:
            chunks.pop(0)
        if chunks and chunks[-1] == [":"]:
            chunks.pop()
        if len(chunks) == 3:
            xa, xb, xc = chunks
            need(
                len(xa) == 5
                and xa[:4] == [TOOLS["CMAKE"][0], "-E", "rm", "-f"]
                and len(xb) >= 4
                and xb[:2] == [TOOLS["AR"][0], "qc"]
                and len(xc) == 2
                and xc[0] == TOOLS["RANLIB"][0],
                "ARCHIVE_SHAPE",
            )
            out = relative_build(xa[4], build)
            need(
                out in libs and relative_build(xb[2], build) == out and relative_build(xc[1], build) == out,
                "ARCHIVE_TARGET",
            )
            t = libs[out]
            objs = [relative_build(x, build) for x in xb[3:]]
            need(
                len(objs) == len(set(objs)) and set(objs) == expected_objects(t) and t not in archive_seen,
                "ARCHIVE_OBJECT",
            )
            archive_seen.add(t)
        elif len(chunks) == 1:
            xa = chunks[0]
            need(len(xa) >= 4 and xa[0] == TOOLS["CXX"][0] and xa.count("-o") == 1, "LINK_SHAPE")
            z = xa.index("-o")
            need(z + 1 < len(xa), "LINK_OUT")
            out = relative_build(xa[z + 1], build)
            need(out in exes and out not in link_seen, "LINK_TARGET")
            members = [relative_build(a, build) for a in xa[1:z] + xa[z + 2 :]]
            objs = [a for a in members if a.endswith(".o")]
            ars = [a for a in members if a in libs]
            need(
                len(members) == len(objs) + len(ars)
                and set(objs) == expected_objects(out)
                and len(objs) == len(set(objs))
                and len(ars) <= 44
                and {libs[a] for a in ars} == closure(out),
                "LINK_MEMBERS",
            )
            link_seen.add(out)
        else:
            raise Hold("NINJA_EXTRA")
    need(
        compile_seen == set(target_tus()) and archive_seen == set(libs.values()) and link_seen == exes, "NINJA_COMPLETE"
    )


def newdir(parent, name):
    need(re.fullmatch(r"[a-z0-9-]+", name) is not None, "PRIVATE_NAME")
    p = parent / name
    need(not os.path.lexists(p), "PRIVATE_EXISTS")
    os.mkdir(p, 0o700)
    need(p.resolve() == p and os.lstat(p).st_uid == os.getuid(), "PRIVATE_OWNER")
    return p


def file_api(build):
    v = build / ".cmake"
    for p in (v, v / "api", v / "api" / "v1", v / "api" / "v1" / "query"):
        need(not os.path.lexists(p), "QUERY_EXISTS")
        os.mkdir(p, 0o700)
    query = v / "api" / "v1" / "query"
    for name in ("codemodel-v2", "cache-v2", "cmakeFiles-v1", "toolchains-v1"):
        owner = {"fd": None}
        QUERY_OWNERS.append(owner)
        try:
            owner["fd"] = os.open(
                query / name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600
            )
            st = os.fstat(owner["fd"])
            need(
                stat.S_ISREG(st.st_mode)
                and st.st_nlink == 1
                and st.st_size == 0
                and st.st_uid == os.getuid()
                and stat.S_IMODE(st.st_mode) == 0o600
                and path_mark(os.lstat(query / name)) == path_mark(st),
                "QUERY_MARK",
            )
            os.close(owner["fd"])
        except BaseException as exc:
            raise Unknown("QUERY_OWNER") from exc
        QUERY_OWNERS.remove(owner)


def model(build, ready):
    reply = build / ".cmake/api/v1/reply"
    need(reply.resolve() == reply, "REPLY_PATH")
    names = os.listdir(reply)
    need(1 <= len(names) <= 64, "REPLY_COUNT")
    indexes = [x for x in names if re.fullmatch(r"index-[A-Za-z0-9_.-]+\.json", x)]
    need(len(indexes) == 1, "REPLY_INDEX")
    index = unique_json(read_output(reply / indexes[0]))

    def get(row):
        f = row["jsonFile"]
        need(type(f) is str and f in names and re.fullmatch(r"[A-Za-z0-9_.-]+\.json", f), "REPLY_FILE")
        return unique_json(read_output(reply / f))

    objects = index["reply"]
    need(set(objects) == {"codemodel-v2", "cache-v2", "cmakeFiles-v1", "toolchains-v1"}, "REPLY_ROLES")
    codemodel = get(objects["codemodel-v2"])
    conf = codemodel["configurations"]
    need(type(conf) is list and len(conf) == 1 and conf[0]["name"] == "", "MODEL_CONFIG")
    targets = conf[0]["targets"]
    toolchains = get(objects["toolchains-v1"])["toolchains"]
    cache = get(objects["cache-v2"])["entries"]
    values = {row["name"]: row["value"] for row in cache}
    need(len(cache) == len(values) and values.get(OPTION) == ("ON" if ready else "OFF"), "CACHE_OPTION")
    if not ready:
        need(
            targets == []
            and toolchains == []
            and not os.path.lexists(build / "compile_commands.json")
            and "CMAKE_CXX_COMPILER" not in values,
            "OFF_DISCOVERY",
        )
        return
    need(
        len(toolchains) == 1
        and toolchains[0]["language"] == "CXX"
        and toolchains[0]["compiler"]["id"] == "GNU"
        and toolchains[0]["compiler"]["version"] == "14.2.0"
        and toolchains[0]["compiler"]["path"] == TOOLS["CXX"][0],
        "ON_COMPILER",
    )
    identities = {x["id"]: x["name"] for x in targets}
    need(len(identities) == len(targets) == 25 and set(identities.values()) == set(TARGETS), "MODEL_TARGETS")
    for row in targets:
        t = row["name"]
        x = get(row)
        need(x["id"] == row["id"] and x["name"] == t and x["type"] == TARGETS[t]["type"], "MODEL_TARGET")
        sources = [normalize_graph_source(s["path"]) for s in x["sources"]]
        need(len(sources) == len(set(sources)) and set(sources) == set(TARGETS[t]["sources"]), "MODEL_SOURCES")
        deps = {identities[s["id"]] for s in x.get("dependencies", []) if s["id"] in identities}
        need(
            len(deps) == len(x.get("dependencies", [])) and set(TARGETS[t]["dependencies"]) <= deps <= closure(t),
            "MODEL_DEPS",
        )
        outfile = archive_path(t) if TARGETS[t]["type"] == "STATIC_LIBRARY" else t
        need([relative_build(s["path"], build) for s in x["artifacts"]] == [outfile], "MODEL_ARTIFACT")
    cc = unique_json(read_output(build / "compile_commands.json"))
    need(type(cc) is list and len(cc) == 29, "COMPILE_COUNT")
    encountered = set()
    for row in cc:
        need(
            row["directory"] == str(build) and set(row) <= {"directory", "command", "arguments", "file", "output"},
            "COMPILE_RECORD",
        )
        need(("command" in row) != ("arguments" in row), "COMPILE_COMMAND")
        args = row["arguments"] if "arguments" in row else split_command(row["command"])
        src, _, obj = compile_args(args, build)
        need(source_arg(row["file"]) == src and src not in encountered, "COMPILE_ROW")
        if "output" in row:
            need(relative_build(row["output"], build) == obj, "COMPILE_OUTPUT")
        encountered.add(src)
    need(encountered == set(target_tus()), "COMPILE_COMPLETE")


def roster(raw, build, ready):
    data = unique_json(raw)
    need(type(data) is dict and data.get("kind") == "ctestInfo" and "tests" in data, "CTEST_SCHEMA")
    version = data.get("version")
    need(
        type(version) is dict
        and set(version) == {"major", "minor"}
        and type(version["major"]) is int
        and type(version["minor"]) is int
        and (version["major"], version["minor"]) == (1, 0),
        "CTEST_SCHEMA",
    )
    tests = data["tests"]
    need(type(tests) is list and len(tests) == (13 if ready else 0), "CTEST_COUNT")
    found = []
    for row in tests:
        name = row["name"]
        need(
            type(row) is dict
            and set(row) <= {"name", "command", "properties", "backtrace"}
            and name in TESTS
            and name not in found
            and row["command"] == [str(build / TESTS[name])],
            "CTEST_COMMAND",
        )
        need(row.get("properties") == [{"name": "WORKING_DIRECTORY", "value": str(build)}], "CTEST_PROPERTIES")
        found.append(name)
    need(found == (list(TESTS) if ready else []), "CTEST_COMPLETE")


def executable_header(raw):
    need(len(raw) >= 64 and raw[:7] == b"\x7fELF\x02\x01\x01", "TEST_ELF")
    row = struct.unpack_from("<16sHHIQQQIHHHHHH", raw)
    need(
        row[1] in (2, 3)
        and row[2] == 62
        and row[3] == 1
        and row[8] == 64
        and row[9] == 56
        and 0 < row[10] <= 64
        and row[5] <= len(raw) - row[9] * row[10],
        "TEST_ELF_HEADER",
    )
    ph = [struct.unpack_from("<IIQQQQQQ", raw, row[5] + i * row[9]) for i in range(row[10])]
    for p in ph:
        need(
            p[2] <= len(raw) and p[5] <= len(raw) - p[2] and p[6] >= p[5] and not (p[0] == 1 and p[1] & 3 == 3),
            "TEST_ELF_SEG",
        )
    dynamic = [p for p in ph if p[0] == 2]
    need(len(dynamic) == 1 and dynamic[0][5] % 16 == 0, "TEST_ELF_DYNAMIC")
    p = dynamic[0]
    tags = []
    for off in range(p[2], p[2] + p[5], 16):
        t, z = struct.unpack_from("<qQ", raw, off)
        if t == 0:
            break
        tags.append((t, z))
    else:
        raise Hold("TEST_ELF_NULL")
    need(not any(t in (15, 29, 0x6FFFFEFA, 0x6FFFFEFB, 0x7FFFFFFD, 0x7FFFFFFF) for t, _ in tags), "TEST_ELF_SEARCH")
    ss = [z for t, z in tags if t == 10]
    st = [z for t, z in tags if t == 5]
    need(len(ss) == len(st) == 1, "TEST_ELF_STR")
    q = [p for p in ph if p[0] == 1 and p[3] <= st[0] and st[0] - p[3] <= p[5] and ss[0] <= p[5] - (st[0] - p[3])]
    need(len(q) == 1, "TEST_ELF_STR_RANGE")
    off = q[0][2] + st[0] - q[0][3]
    table = raw[off : off + ss[0]]
    needed = []
    for t, z in tags:
        if t == 1:
            end = table.find(b"\0", z)
            need(0 <= z < end, "TEST_ELF_NAME")
            needed.append(table[z:end].decode("ascii"))
    need(
        len(needed) == len(set(needed))
        and set(needed) <= {"libstdc++.so.6", "libgcc_s.so.1", "libc.so.6", "libm.so.6"},
        "TEST_ELF_PROVIDER",
    )
    return needed


def verify_ctest(raw):
    text = raw.decode("utf-8", "strict")
    need(text.count("100% tests passed, 0 tests failed out of 13") == 1, "CTEST_PASS")
    expected = []
    for i, (name, _) in enumerate(DATA["tests"], 1):
        for line in EXPECTED[name].splitlines():
            expected.append(f"{i}: {line}")
    lines = text.splitlines()
    observed = [line for line in lines if re.match(r"^\d+: (?:ZIP_|clean_user_root_neutral )", line)]
    need(observed == expected, "CTEST_MARKERS")


def refuse(fn):
    try:
        fn()
    except Hold:
        return
    raise Hold("NEUTRAL_REFUSAL")


def neutral():
    need(
        len(ROLE_PINS) == 50
        and len(TARGETS) == 25
        and len(TESTS) == 13
        and len(target_tus()) == 29
        and len(TOOLS) == 8
        and set(EXPECTED) == set(TESTS),
        "NEUTRAL_ROSTER",
    )
    need(sum(d["type"] == "STATIC_LIBRARY" for d in TARGETS.values()) == 12, "NEUTRAL_TARGET")
    need(sum(len(s.splitlines()) for s in EXPECTED.values()) == 14, "NEUTRAL_LINES")
    test_build = Path("/home/runner/work/_temp/neutral")
    controls = 0
    inc_count = 0
    for src, t in target_tus().items():
        obj = object_path(t, src)
        includes = sorted(target_includes(t))
        inc_count += len(includes)
        args = [TOOLS["CXX"][0], *sorted(FLAGS), *("-I" + p for p in includes), "-o", obj, "-c", str(SOURCE / src)]
        need(compile_args(args, test_build) == (src, t, obj), "NEUTRAL_COMPILE")
        need(
            compile_args(args + ["-MD", "-MT", obj, "-MF", obj + ".d"], test_build, True) == (src, t, obj),
            "NEUTRAL_NINJA",
        )
        for foreign in ("-DUNREVIEWED=1", "-fplugin=/other.so", "-I/other"):
            refuse(lambda args=args, foreign=foreign: compile_args(args + [foreign], test_build))
        controls += 5
        remove = "-I" + includes[0]
        refuse(lambda args=args, remove=remove: compile_args([v for v in args if v != remove], test_build))
        refuse(lambda args=args, remove=remove: compile_args(args + [remove], test_build))
        refuse(lambda args=args, src=src: compile_args(args[:-1] + [src], test_build))
        refuse(lambda args=args, src=src: compile_args(args[:-1] + [str(SOURCE) + "/./" + src], test_build))
        bad_obj = list(args)
        bad_obj[bad_obj.index("-o") + 1] = "./" + obj
        refuse(lambda bad_obj=bad_obj: compile_args(bad_obj, test_build))
        controls += 5
        foreign = sorted(INCLUDES - set(includes))
        if foreign:
            refuse(lambda args=args, foreign=foreign: compile_args(args + ["-I" + foreign[0]], test_build))
            controls += 1
    need(controls == 311 and inc_count == 65, "NEUTRAL_COMPILE_COUNT")
    first = next(p for p in target_tus() if p.startswith("clean_product_user_root/"))
    need(
        normalize_graph_source(str(SOURCE / first)) == first
        and normalize_graph_source(first.removeprefix("clean_product_user_root/")) == first,
        "NEUTRAL_FILE_API",
    )
    for bad in (
        str(SOURCE) + "/./" + first,
        "./" + first.removeprefix("clean_product_user_root/"),
        "../clean_product/flzip_raw_multi.cpp",
        "/foreign/flzip_raw_multi.cpp",
    ):
        refuse(lambda bad=bad: normalize_graph_source(bad))
    data = {"kind": "ctestInfo", "version": {"major": 1, "minor": 0}, "tests": []}

    def encoded(obj):
        return json.dumps(obj).encode("ascii")

    roster(encoded(data), test_build, False)
    rows = [
        {
            "name": name,
            "command": [str(test_build / target)],
            "properties": [{"name": "WORKING_DIRECTORY", "value": str(test_build)}],
        }
        for name, target in TESTS.items()
    ]
    data["tests"] = rows
    roster(encoded(data), test_build, True)
    props = [
        ("DISABLED", True),
        ("WILL_FAIL", True),
        ("SKIP_RETURN_CODE", 0),
        ("ENVIRONMENT", ["X=1"]),
        ("ENVIRONMENT_MODIFICATION", ["X=set:1"]),
        ("SKIP_REGULAR_EXPRESSION", ["x"]),
        ("PASS_REGULAR_EXPRESSION", ["x"]),
        ("FAIL_REGULAR_EXPRESSION", ["x"]),
        ("TIMEOUT", 1),
        ("UNREVIEWED", True),
    ]
    for name, value in props:
        changed = unique_json(encoded(data))
        changed["tests"][0]["properties"].append({"name": name, "value": value})
        refuse(lambda changed=changed: roster(encoded(changed), test_build, True))
    for mode in ("missing", "duplicate", "cwd", "command", "order", "config"):
        changed = unique_json(encoded(data))
        row = changed["tests"][0]
        if mode == "missing":
            row["properties"] = []
        elif mode == "duplicate":
            row["properties"] *= 2
        elif mode == "cwd":
            row["properties"][0]["value"] = "/foreign"
        elif mode == "command":
            row["command"] = ["/foreign"]
        elif mode == "order":
            changed["tests"] = list(reversed(changed["tests"]))
        else:
            row["config"] = "Release"
        refuse(lambda changed=changed: roster(encoded(changed), test_build, True))
    for version in (
        {"major": True, "minor": 0},
        {"major": 1, "minor": False},
        {"major": 1, "minor": 0, "foreign": 0},
        {"major": 2, "minor": 0},
    ):
        refuse(
            lambda version=version: roster(
                encoded({"kind": "ctestInfo", "version": version, "tests": []}), test_build, False
            )
        )
    refuse(lambda: roster(encoded({"kind": "ctestInfo", "version": {"major": 1, "minor": 0}}), test_build, False))
    base = {"CMakeFiles", "CMakeCache.txt", "build.ninja"}
    files = {".ninja_log", ".ninja_deps", next(iter(TESTS.values()))}
    dirs = {"Testing"}
    need(generated_baseline_admitted(base, files, dirs), "NEUTRAL_GENERATED_BASE")
    for foreign in ("Testing", next(iter(TESTS.values())), ".ninja_log"):
        need(not generated_baseline_admitted(base | {foreign}, files, dirs), "NEUTRAL_GENERATED_REFUSAL")
    for end, now, expected in ((37, 0, True), (37, 36, True), (37, 37, False), (37, 38, False)):
        need(deadline_positive(end, now) is expected, "NEUTRAL_DEADLINE")
    need(
        charge_extent(MAX_STOCK_TOTAL - MAX_STOCK, MAX_STOCK, MAX_STOCK, MAX_STOCK_TOTAL) == MAX_STOCK_TOTAL
        and charge_extent(MAX_ARTIFACT_TOTAL - MAX_ARTIFACT, MAX_ARTIFACT, MAX_ARTIFACT, MAX_ARTIFACT_TOTAL)
        == MAX_ARTIFACT_TOTAL
        and charge_extent(0, 0, MAX_META, MAX_META, True) == 0,
        "NEUTRAL_CHARGE",
    )
    for total, extent, cap, aggregate in (
        (0, MAX_STOCK + 1, MAX_STOCK, MAX_STOCK_TOTAL),
        (MAX_STOCK_TOTAL, 1, MAX_STOCK, MAX_STOCK_TOTAL),
        (0, MAX_ARTIFACT + 1, MAX_ARTIFACT, MAX_ARTIFACT_TOTAL),
        (MAX_ARTIFACT_TOTAL, 1, MAX_ARTIFACT, MAX_ARTIFACT_TOTAL),
        (0, -1, MAX_META, MAX_META),
        (0, MAX_META + 1, MAX_META, MAX_META),
    ):
        refuse(
            lambda total=total, extent=extent, cap=cap, aggregate=aggregate: charge_extent(
                total, extent, cap, aggregate
            )
        )
    print(
        "ZIP_CLEAN_GRAPH_HOSTED_SOURCE R2 PASS roles=50 targets=25 tus=29 tests=13 exact_markers=14 "
        "compile_controls=311 includes=65 fileapi_controls=6 ctest_controls=23 charge_controls=9 "
        "baseline_controls=4 deadline_controls=4 native=NO stock=NO"
    )


def actual():
    need(
        sys.platform == "linux"
        and os.uname().machine == "x86_64"
        and sys.version_info[:3] == (3, 12, 3)
        and os.environ.get(IMAGE_OS_ENV) == "ubuntu24"
        and os.environ.get(IMAGE_VERSION_ENV) == IMAGE
        and os.environ.get("RUNNER_OS") == "Linux"
        and os.environ.get("RUNNER_ARCH") == "X64",
        "HOST",
    )
    parent = os.environ.get("FLITZ_EXPECTED_PARENT", ZERO)
    head = os.environ.get("GITHUB_SHA", "")
    need(
        re.fullmatch(r"[0-9a-f]{40}", parent) is not None
        and parent != ZERO
        and re.fullmatch(r"[0-9a-f]{40}", head) is not None
        and head != ZERO
        and head != parent
        and os.environ.get("FLITZ_OBSERVED_BEFORE") == parent
        and os.environ.get("FLITZ_OBSERVED_AFTER") == head
        and os.environ.get("GITHUB_REPOSITORY") == "strmt7/FlitzZip"
        and os.environ.get("GITHUB_EVENT_NAME") == "push"
        and os.environ.get("GITHUB_REF") == "refs/heads/main"
        and os.environ.get("GITHUB_WORKSPACE") == str(SOURCE)
        and os.environ.get("RUNNER_TEMP") == str(TEMP),
        "EVENT",
    )
    uid = os.getuid()
    need(
        uid != 0
        and SOURCE.resolve() == SOURCE
        and TEMP.resolve() == TEMP
        and SOURCE != TEMP
        and SOURCE not in TEMP.parents
        and TEMP not in SOURCE.parents,
        "ROOT",
    )
    need(
        os.lstat(TEMP).st_uid == uid and stat.S_ISDIR(os.lstat(TEMP).st_mode) and not os.lstat(TEMP).st_mode & 0o022,
        "TEMP_ROOT",
    )
    rid = os.environ.get("GITHUB_RUN_ID", "")
    attempt = os.environ.get("GITHUB_RUN_ATTEMPT", "")
    need(
        re.fullmatch(r"[1-9][0-9]{0,20}", rid) is not None and re.fullmatch(r"[1-9][0-9]{0,4}", attempt) is not None,
        "RUN_ID",
    )
    # Standard free hosted runner, root explicit engineering trust boundary; no stock supplier/title inference.
    tool_bodies = {n: Body(Path(p), MAX_STOCK, {0}, budget="stock") for n, (p, _, _) in TOOLS.items()}
    need(sum(len(x.raw) for x in tool_bodies.values()) == CHARGED["stock"], "STOCK_TOTAL")
    source_bodies = [Body(SOURCE / n, 2 * 1024 * 1024, {0, uid}, p) for n, p in ROLE_PINS.items()]
    need(sum(len(x.raw) for x in source_bodies) == sum(x[0] for x in ROLE_PINS.values()), "SOURCE_TOTAL")
    repeat_all()
    free = os.statvfs(TEMP)
    need(free.f_bavail * free.f_frsize >= 8 * 1024**3, "SPACE")
    soft, hard = resource.getrlimit(resource.RLIMIT_FSIZE)
    need(soft == resource.RLIM_INFINITY or soft >= MAX_ARTIFACT, "RLIMIT")
    resource.setrlimit(resource.RLIMIT_FSIZE, (MAX_ARTIFACT, hard))
    private = newdir(TEMP, "flitz-clean-user-root-" + rid + "-" + attempt)
    home, scratch = newdir(private, "home"), newdir(private, "tmp")
    off, on = newdir(private, "off"), newdir(private, "on")
    env = {
        "PATH": "/usr/bin:/usr/local/bin",
        "HOME": str(home),
        "TMPDIR": str(scratch),
        "LANG": "C",
        "LC_ALL": "C",
        "TZ": "UTC",
    }
    for path, args, expected in TOOLS.values():
        out, err = direct([path, *args], private, env, 30)
        need(err == b"" and out.decode("ascii").splitlines()[0] == expected, "VERSION")
    source_dir = SOURCE / "clean_product_user_root"
    cmake = TOOLS["CMAKE"][0]
    ctest = TOOLS["CTEST"][0]
    ninja = TOOLS["NINJA"][0]
    for b in (off, on):
        file_api(b)
    args = [cmake, "-S", str(source_dir), "-B", str(off), "-G", "Ninja", "-DCMAKE_MAKE_PROGRAM:FILEPATH=" + ninja]
    direct(args, private, env, 120)
    hold_controls(off, False)
    model(off, False)
    out, err = direct([ctest, "--test-dir", str(off), "--show-only=json-v1"], private, env, 30)
    need(err == b"", "OFF_CTEST_ERR")
    roster(out, off, False)
    args = [
        cmake,
        "-S",
        str(source_dir),
        "-B",
        str(on),
        "-G",
        "Ninja",
        "-D" + OPTION + ":BOOL=ON",
        "-DCMAKE_MAKE_PROGRAM:FILEPATH=" + ninja,
        "-DCMAKE_CXX_COMPILER:FILEPATH=" + TOOLS["CXX"][0],
        "-DCMAKE_LINKER:FILEPATH=" + TOOLS["LINKER"][0],
        "-DCMAKE_AR:FILEPATH=" + TOOLS["AR"][0],
        "-DCMAKE_RANLIB:FILEPATH=" + TOOLS["RANLIB"][0],
        "-DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON",
    ]
    direct(args, private, env, 180)
    hold_controls(on, True)
    model(on, True)
    targets = list(TESTS.values())
    out, err = direct([ninja, "-t", "commands", *targets], on, env, 60)
    need(err == b"", "NINJA_ERR")
    ninja_commands(out, on)
    direct([cmake, "--build", str(on), "--parallel", "1", "--target", *targets], private, env, 1200)
    for t, row in TARGETS.items():
        path = on / (archive_path(t) if row["type"] == "STATIC_LIBRARY" else t)
        body = hold_output(path, MAX_ARTIFACT)
        if row["type"] == "STATIC_LIBRARY":
            need(body.startswith(b"!<arch>\n"), "ARCHIVE_MAGIC")
        else:
            executable_header(body)
    out, err = direct([ctest, "--test-dir", str(on), "--show-only=json-v1"], private, env, 30)
    need(err == b"", "ON_CTEST_ERR")
    roster(out, on, True)
    out, err = direct(
        [ctest, "--test-dir", str(on), "--no-tests=error", "--parallel", "1", "--verbose", "--output-on-failure"],
        private,
        env,
        600,
    )
    need(err == b"", "CTEST_ERR")
    verify_ctest(out)
    need(
        CHILDREN == MAX_CHILDREN and not ACTIVE and not QUERY_OWNERS and len(HELD_OUTPUTS) == 33,
        "CHILDREN_AND_OUTPUT_OWNERS",
    )
    repeat_all()
    stock = {n: [len(b.raw), digest(b.raw)] for n, b in tool_bodies.items()}
    close_all()
    print(
        "ZIP_CLEAN_GRAPH_HOSTED_R2 PASS "
        + json.dumps(
            {
                "stock": stock,
                "sourceRoles": 50,
                "offTargets": 0,
                "onStatic": 12,
                "onContracts": 13,
                "translationUnits": 29,
                "ctest": 13,
                "markers": 14,
                "children": CHILDREN,
                "heldGeneratedRoles": len(HELD_OUTPUTS),
                "heldGeneratedBytes": CHARGED["artifact"],
                "package": "NO",
                "user": "NO",
                "nativeWin32": "NO",
                "shippingTitle": "UNASSESSED",
            },
            sort_keys=True,
            separators=(",", ":"),
        )
    )


if __name__ == "__main__":
    try:
        if sys.argv[1:] == ["--neutral"]:
            neutral()
        elif sys.argv[1:] == ["--engineering"]:
            actual()
        else:
            raise Hold("ARGS")
    except Unknown as exc:
        # Never signal, close parent/reader or take a successor on unknown ownership.
        print("ZIP_CLEAN_GRAPH_HOSTED_R1b3 HOLD UNKNOWN " + str(exc), flush=True)
        while True:
            time.sleep(60)
    except (Hold, OSError, KeyError, TypeError, ValueError, IndexError, UnicodeError, struct.error) as exc:
        # No raw messages or path/body in typed receipt. No cleanup or successor after refusal.
        reason = str(exc) if isinstance(exc, Hold) else "SCHEMA_OR_OS"
        print("ZIP_CLEAN_GRAPH_HOSTED_R1b3 HOLD " + reason, flush=True)
        raise SystemExit(78) from None
