"""Original standalone clean user-root source graph contracts.

These are immutable source-byte and textual dependency witnesses, not a
CMake configuration, native filesystem, Store, entitlement, or rights test.
"""

import hashlib
import os
import re
import stat
import unittest
from pathlib import Path
from types import SimpleNamespace

ROLE_PINS = (
    ("clean_product/flzip_raw_multi.cpp", 15362, "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1"),
    ("clean_product/flzip_raw_multi.hpp", 2451, "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847"),
    (
        "clean_product_create/flzip_raw_create.cpp",
        2195,
        "f758e1873c906c23d2cfef1180876f7e90e9a60ad3cde0bb3fc6eccf0e1d91cd",
    ),
    (
        "clean_product_create/flzip_raw_create.hpp",
        8078,
        "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3",
    ),
    (
        "clean_product_create/flzip_raw_create_controller.hpp",
        20703,
        "951ce679e74d1311b5c12d0e136ade23a825b9dc8d77d63f45f7d53f98bcf6d8",
    ),
    (
        "clean_product_user_root/CMakeLists.txt",
        24080,
        "d01b3bd7d069d30f134f733b416c8b25d65bdf1d60067cd1f147a281cabf18a4",
    ),
    ("clean_product_user_root/README.md", 7404, "57e60eeba7ba1ae83eed618727fb4486771214de9cd24a6242ee2404e2d82406"),
    (
        "clean_product_user_root/flzip_clean_cli.cpp",
        25431,
        "0c668e7b614c1ff6954c7c3d85bc9100fbb01950513aa46be97ee2e64d82e220",
    ),
    (
        "clean_product_user_root/flzip_clean_cli.hpp",
        9659,
        "edb5d5fb68091f94f7d6ae178a7b989c67bfa85de7cbefe42b2e37e3d3df4d78",
    ),
    (
        "clean_product_user_root/flzip_clean_cli_contract.cpp",
        114901,
        "30cfa14fa8577d6ec5addc1b548e6f7d6fb096153b53affff5fa662a2a7a546c",
    ),
    (
        "clean_product_user_root/flzip_complete_archive_hash_contract.cpp",
        7096,
        "1d38071c8576a37084e6ca81773e1362f7f2f967978bc1769750f53b38d7aeb2",
    ),
    (
        "clean_product_user_root/flzip_user_root_create_handoff.cpp",
        23916,
        "ee47a2ecd486124a126f8c431541605ee2bfa9b90b0f61924455ede8dfd30bcb",
    ),
    (
        "clean_product_user_root/flzip_user_root_create_handoff.hpp",
        8899,
        "548283c29159d051b0601e9b215847dd155a17faa60211066d5b4c4b29527343",
    ),
    (
        "clean_product_user_root/flzip_user_root_create_handoff_contract.cpp",
        62782,
        "319fbe7fa4a8b49351ff3140ec2d7d323d8afb336aa10a4c632b555fb5dd1746",
    ),
    (
        "clean_product_user_root/flzip_user_root_join_fixture.hpp",
        38972,
        "61c02b53073564f42871930a66040958a418b7a3a0713745a3d7e3f1588abd29",
    ),
    (
        "clean_product_user_root/flzip_user_root_join_records.cpp",
        6539,
        "2c2b488ce2e983d5ab761163ad8957cb190d68d7654ce20f40589a2f9fa0c241",
    ),
    (
        "clean_product_user_root/flzip_user_root_join_records.hpp",
        3213,
        "5bdcc69ec83fac3d4fe494ca8714d6074a980a3939b18b6ff5e21c539ca3eea6",
    ),
    (
        "clean_product_user_root/flzip_user_root_join_records_contract.cpp",
        13636,
        "b0f2d03432b4efa54c8d8ab63cc95c70b20991dfdf671f5f0a981ac0f27bcb5b",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend.cpp",
        43833,
        "74db91f437239376c2d80e1d5ed1fb171e1b20a85e2f07fe1e6468f584988ed4",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
        12929,
        "cf0f060cb3fb89b6a3aa975fc5b2bc18061efc19870f5fddff443c27dd7b07e4",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend_contract.cpp",
        43845,
        "897e4b7a8c68af78036198d3226dabbbba95130e0623f5fdc71531b6b68838d5",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
        30088,
        "91598c7cc44877643e1b31d22d90a17a11a79de6f1a8ac1745c7f56dd6a92570",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
        10633,
        "5116ac22663b4fe6fc6e180b46d8c45066c3b46e77e7495f9253fd0b7d00133b",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records_contract.cpp",
        49106,
        "c277af37c3cc67f4ec02f0a3d37e169bdf5ac1de2767ac8f91bd1a5692665b97",
    ),
    (
        "clean_product_user_root/flzip_user_root_output_stage.cpp",
        27304,
        "977cdeb7b11c6b6d23e9805ba0d1b8ca5a523af273b5d9a7a0b0e1ae0c15d033",
    ),
    (
        "clean_product_user_root/flzip_user_root_output_stage.hpp",
        10758,
        "57ac8c0754c25b6302f667da6d238146283beb64f0c9aca9e4fe7d438d212e29",
    ),
    (
        "clean_product_user_root/flzip_user_root_output_stage_contract.cpp",
        45577,
        "aaf7abbfe59d1ef35f39b781814128d0e02557e9b2c8d1283d807ccdcf60480d",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot.cpp",
        29915,
        "054d8e92c730fdee7a6c445066166f6dafc5bb0f1b826078dcf8e8da84abebaf",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot.hpp",
        16277,
        "3f071a72e8c9c1d503b04a259d01a3445e767bd7c568dcd04f47a5478c8d104d",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_contract.cpp",
        26208,
        "66a5fec8f23a64fdca6dcc56f327ba35b088de350da7918a8dc7a9466185b013",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.cpp",
        31855,
        "933e2e5c5cb0362c6b5f19c6413305f991b5be4567d749502b8d53f35f55abd9",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp",
        569,
        "867aa3f9b66e285088bfa4a31567755de782bf7fb66ba834db5152df3e4fb0b1",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.cpp",
        123531,
        "66c11c8e2887787ec34055ef07f51fdf0e4313add426f8166636dc8e381d347d",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp",
        647,
        "19d4bba7384613dddf278573f880d20f555ef425c666b48f29be9486b47954f2",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.cpp",
        49568,
        "7a07616654f6e61881610c6622080e2c1d0ae31bc58b64e7ad83f32571aa7dea",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp",
        618,
        "3f46ef3cab0baae36f224f6af69f5bd07fc3933d49e200504f0e467c35daa62c",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.cpp",
        25065,
        "34c34f6165e422a910fcb8858facc470787d7c0a906785676fd954b4cf95a670",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp",
        654,
        "f0e34fb66da30f97e4188138f97a638ddc7d1dac1337d0fdd7feaa1dd5e97e1f",
    ),
    (
        "clean_product_user_root/flzip_user_root_source_borrow.cpp",
        18032,
        "93ed5c1520fa8fe997090c3feee29c43ebfffc306ec861fca5a55869020a29ad",
    ),
    (
        "clean_product_user_root/flzip_user_root_source_borrow.hpp",
        4822,
        "1e4174d449f897646e233c757c165b3038b0acc3235e4c1dcfbbf675afe311aa",
    ),
    (
        "clean_product_user_root/flzip_user_root_source_borrow_contract.cpp",
        30675,
        "ce5a14a49ce111471a6cabf8febe4b7cae581041c2feb390ce0cea2accf0c9d3",
    ),
    (
        "clean_product_user_root/flzip_user_root_source_roster_contract.cpp",
        94510,
        "c532a10d0d0f2d04a78e77df321c463e59b6ad2dd240fa92f6a4550206c3edd9",
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.cpp",
        11019,
        "d0796165a6359e3cfeec7b9099fc27d23f35c30c483af65cefdfa5831052ae8a",
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.hpp",
        2729,
        "835b58dc4266151ce3806c55b6e5d9ad67772733211bbfbc2d1b275644b2f256",
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records_contract.cpp",
        27641,
        "cb617a0b12244ef259fb250919d935c6073f25de720ce4f832dc7374cece6dab",
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_read_profile_contract.cpp",
        18647,
        "18fb25bc321e16bd69c90be55c758cc1baca4cbe5b8775565020af02db37479c",
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.cpp",
        30340,
        "d6acd7b31c0acf7b417276ed6f2dc264fead0086475f8b9daceb805881bc2de1",
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.hpp",
        6279,
        "f9b9dae0cbfc765c3ed0a658ee31f3246ce3fde123a58217600115936fed32d8",
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader_contract.cpp",
        38032,
        "a1ad0cad8178b6c603cc43f8d4802eaa42b37244d9dd5b5492e8de74840fcd29",
    ),
)

QUOTE_EDGES = (
    ("clean_product/flzip_raw_multi.cpp", ("clean_product/flzip_raw_multi.hpp",)),
    ("clean_product/flzip_raw_multi.hpp", ()),
    ("clean_product_create/flzip_raw_create.cpp", ("clean_product_create/flzip_raw_create_controller.hpp",)),
    ("clean_product_create/flzip_raw_create.hpp", ("clean_product/flzip_raw_multi.hpp",)),
    ("clean_product_create/flzip_raw_create_controller.hpp", ("clean_product_create/flzip_raw_create.hpp",)),
    ("clean_product_user_root/flzip_clean_cli.cpp", ("clean_product_user_root/flzip_clean_cli.hpp",)),
    ("clean_product_user_root/flzip_clean_cli.hpp", ("clean_product_user_root/flzip_user_root_snapshot.hpp",)),
    ("clean_product_user_root/flzip_clean_cli_contract.cpp", ("clean_product_user_root/flzip_clean_cli.hpp",)),
    (
        "clean_product_user_root/flzip_complete_archive_hash_contract.cpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_create_handoff.cpp",
        ("clean_product_user_root/flzip_user_root_create_handoff.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_create_handoff.hpp",
        (
            "clean_product_user_root/flzip_user_root_join_records.hpp",
            "clean_product_user_root/flzip_user_root_source_borrow.hpp",
            "clean_product_user_root/flzip_user_root_output_stage.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_create_handoff_contract.cpp",
        (
            "clean_product_user_root/flzip_user_root_create_handoff.hpp",
            "clean_product_user_root/flzip_user_root_join_fixture.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_join_fixture.hpp",
        ("clean_product_user_root/flzip_user_root_join_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_join_records.cpp",
        ("clean_product_user_root/flzip_user_root_join_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_join_records.hpp",
        (
            "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
            "clean_product_create/flzip_raw_create.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_join_records_contract.cpp",
        ("clean_product_user_root/flzip_user_root_join_fixture.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend.cpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend_contract.cpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
        ("clean_product_user_root/flzip_user_root_win32_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records_contract.cpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_output_stage.cpp",
        ("clean_product_user_root/flzip_user_root_output_stage.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_output_stage.hpp",
        (
            "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
            "clean_product_create/flzip_raw_create.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_output_stage_contract.cpp",
        ("clean_product_user_root/flzip_user_root_output_stage.hpp",),
    ),
    ("clean_product_user_root/flzip_user_root_snapshot.cpp", ("clean_product_user_root/flzip_user_root_snapshot.hpp",)),
    ("clean_product_user_root/flzip_user_root_snapshot.hpp", ("clean_product/flzip_raw_multi.hpp",)),
    (
        "clean_product_user_root/flzip_user_root_snapshot_contract.cpp",
        (
            "clean_product_user_root/flzip_user_root_snapshot.hpp",
            "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp",
            "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp",
            "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp",
            "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.cpp",
        ("clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp",
        ("clean_product_user_root/flzip_user_root_snapshot.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.cpp",
        ("clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp",
        ("clean_product_user_root/flzip_user_root_snapshot.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.cpp",
        ("clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp",
        ("clean_product_user_root/flzip_user_root_snapshot.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.cpp",
        ("clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp",
        ("clean_product_user_root/flzip_user_root_snapshot.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_source_borrow.cpp",
        ("clean_product_user_root/flzip_user_root_source_borrow.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_source_borrow.hpp",
        (
            "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
            "clean_product_create/flzip_raw_create.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_source_borrow_contract.cpp",
        ("clean_product_user_root/flzip_user_root_source_borrow.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_source_roster_contract.cpp",
        ("clean_product_user_root/flzip_user_root_snapshot.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.cpp",
        ("clean_product_user_root/flzip_user_root_win32_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.hpp",
        ("clean_product_user_root/flzip_user_root_snapshot.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records_contract.cpp",
        ("clean_product_user_root/flzip_user_root_win32_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_read_profile_contract.cpp",
        (
            "clean_product_user_root/flzip_clean_cli.hpp",
            "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.cpp",
        ("clean_product_user_root/flzip_user_root_archive_reader.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.hpp",
        (
            "clean_product_user_root/flzip_clean_cli.hpp",
            "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader_contract.cpp",
        ("clean_product_user_root/flzip_user_root_archive_reader.hpp",),
    ),
)

STATIC = (
    "flitzzip_clean_user_root_snapshot",
    "flitzzip_clean_user_root_win32_records",
    "flitzzip_clean_user_root_native_records",
    "flitzzip_clean_user_root_session",
    "flitzzip_clean_user_root_source_borrow",
    "flitzzip_clean_user_root_output_stage",
    "flitzzip_clean_cli_raw_model",
    "flitzzip_clean_cli_dispatch",
    "flitzzip_clean_user_root_raw_create",
    "flitzzip_clean_user_root_join_records",
    "flitzzip_clean_user_root_create_handoff",
    "flitzzip_clean_user_root_archive_reader",
)
CONTRACTS = (
    "flitzzip_clean_user_root_snapshot_contract",
    "flitzzip_clean_user_root_win32_records_contract",
    "flitzzip_clean_user_root_native_records_contract",
    "flitzzip_clean_user_root_session_contract",
    "flitzzip_clean_user_root_source_borrow_contract",
    "flitzzip_clean_user_root_archive_hash_contract",
    "flitzzip_clean_user_root_source_roster_contract",
    "flitzzip_clean_user_root_output_stage_contract",
    "flitzzip_clean_cli_contract",
    "flitzzip_clean_user_root_join_records_contract",
    "flitzzip_clean_user_root_create_handoff_contract",
    "flitzzip_clean_user_root_archive_read_profile_contract",
    "flitzzip_clean_user_root_archive_reader_contract",
)
LINKS = (
    ("flitzzip_clean_user_root_win32_records", "PUBLIC", "flitzzip_clean_user_root_snapshot"),
    ("flitzzip_clean_user_root_native_records", "PUBLIC", "flitzzip_clean_user_root_win32_records"),
    ("flitzzip_clean_user_root_session", "PUBLIC", "flitzzip_clean_user_root_native_records"),
    ("flitzzip_clean_user_root_source_borrow", "PUBLIC", "flitzzip_clean_user_root_session"),
    ("flitzzip_clean_user_root_output_stage", "PUBLIC", "flitzzip_clean_user_root_native_records"),
    ("flitzzip_clean_user_root_snapshot_contract", "PRIVATE", "flitzzip_clean_user_root_snapshot"),
    ("flitzzip_clean_user_root_win32_records_contract", "PRIVATE", "flitzzip_clean_user_root_win32_records"),
    ("flitzzip_clean_user_root_native_records_contract", "PRIVATE", "flitzzip_clean_user_root_native_records"),
    ("flitzzip_clean_user_root_session_contract", "PRIVATE", "flitzzip_clean_user_root_session"),
    ("flitzzip_clean_user_root_source_borrow_contract", "PRIVATE", "flitzzip_clean_user_root_source_borrow"),
    ("flitzzip_clean_user_root_archive_hash_contract", "PRIVATE", "flitzzip_clean_user_root_native_records"),
    ("flitzzip_clean_user_root_source_roster_contract", "PRIVATE", "flitzzip_clean_user_root_snapshot"),
    ("flitzzip_clean_user_root_output_stage_contract", "PRIVATE", "flitzzip_clean_user_root_output_stage"),
    ("flitzzip_clean_cli_dispatch", "PUBLIC", "flitzzip_clean_cli_raw_model", "flitzzip_clean_user_root_snapshot"),
    ("flitzzip_clean_cli_contract", "PRIVATE", "flitzzip_clean_cli_dispatch"),
    ("flitzzip_clean_user_root_raw_create", "PUBLIC", "flitzzip_clean_cli_raw_model"),
    ("flitzzip_clean_user_root_join_records", "PUBLIC", "flitzzip_clean_user_root_native_records"),
    (
        "flitzzip_clean_user_root_create_handoff",
        "PUBLIC",
        "flitzzip_clean_user_root_source_borrow",
        "flitzzip_clean_user_root_output_stage",
        "flitzzip_clean_user_root_join_records",
        "flitzzip_clean_user_root_raw_create",
    ),
    ("flitzzip_clean_user_root_join_records_contract", "PRIVATE", "flitzzip_clean_user_root_join_records"),
    ("flitzzip_clean_user_root_create_handoff_contract", "PRIVATE", "flitzzip_clean_user_root_create_handoff"),
    (
        "flitzzip_clean_user_root_archive_reader",
        "PUBLIC",
        "flitzzip_clean_user_root_native_records",
        "flitzzip_clean_cli_dispatch",
    ),
    (
        "flitzzip_clean_user_root_archive_read_profile_contract",
        "PRIVATE",
        "flitzzip_clean_user_root_native_records",
        "flitzzip_clean_cli_dispatch",
    ),
    (
        "flitzzip_clean_user_root_archive_reader_contract",
        "PRIVATE",
        "flitzzip_clean_user_root_archive_reader",
    ),
)
CTEST = (
    ("clean_user_root_snapshot_contract", "flitzzip_clean_user_root_snapshot_contract"),
    ("clean_user_root_win32_records_contract", "flitzzip_clean_user_root_win32_records_contract"),
    ("clean_user_root_native_records_contract", "flitzzip_clean_user_root_native_records_contract"),
    ("clean_user_root_session_contract", "flitzzip_clean_user_root_session_contract"),
    ("clean_user_root_source_borrow_contract", "flitzzip_clean_user_root_source_borrow_contract"),
    ("clean_user_root_archive_hash_contract", "flitzzip_clean_user_root_archive_hash_contract"),
    ("clean_user_root_source_roster_contract", "flitzzip_clean_user_root_source_roster_contract"),
    ("clean_user_root_output_stage_contract", "flitzzip_clean_user_root_output_stage_contract"),
    ("clean_cli_contract", "flitzzip_clean_cli_contract"),
    ("clean_user_root_join_records_contract", "flitzzip_clean_user_root_join_records_contract"),
    ("clean_user_root_create_handoff_contract", "flitzzip_clean_user_root_create_handoff_contract"),
    ("clean_user_root_archive_read_profile_contract", "flitzzip_clean_user_root_archive_read_profile_contract"),
    ("clean_user_root_archive_reader_contract", "flitzzip_clean_user_root_archive_reader_contract"),
)
GROUP = "clean_product_user_root/"
CONFIG = GROUP + "CMakeLists.txt"
PINS = {path: (size, digest) for path, size, digest in ROLE_PINS}
REPARSE = getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)


def require(condition, reason):
    """Refuse an unknown source state rather than treating it as success."""
    if not condition:
        raise ValueError(reason)


def plain(mark, directory):
    """A bounded path-shape observation, not native FileID authority."""
    kind = stat.S_ISDIR(mark.st_mode) if directory else stat.S_ISREG(mark.st_mode)
    return kind and not (getattr(mark, "st_file_attributes", 0) & REPARSE)


def mark_of(info, windows):
    """Preserve each full view; require Windows birthtime."""
    mark = (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
        getattr(info, "st_file_attributes", 0),
    )
    if not windows:
        return mark
    birth = getattr(info, "st_birthtime_ns", None)
    require(type(birth) is int, "SOURCE_BIRTHTIME")
    return (*mark, birth)


def cross_marks_equal(held, named, windows):
    """Compare fields with corresponding meanings across the two views."""
    extent = 9 if windows else 8
    require(len(held) == len(named) == extent, "SOURCE_MARK_SHAPE")
    if windows:
        # Windows path stat reports birthtime in ctime; fstat reports
        # ChangeTime. Each full ctime remains in its own view.
        return held[:6] == named[:6] and held[7:] == named[7:]
    return held == named


def same_view_marks_equal(before, after):
    """Retain every field, including ctime, within each view."""
    return before == after


def initial_mark_refusal(role, initial_plain, held_mark=None, named_mark=None, windows=False):
    """Report only the low-eight differences and separate Windows birthtime."""
    ordinal = tuple(PINS).index(role) + 1
    prefix = f"SOURCE_MARK phase=HELD_INITIAL ordinal={ordinal}"
    if not initial_plain:
        suffix = " birthDelta=UNOBSERVED" if windows else ""
        return prefix + " plain=0 low8=UNOBSERVED" + suffix
    mask = sum(
        1 << index
        for index, (held, named) in enumerate(zip(held_mark[:8], named_mark[:8], strict=True))
        if held != named
    )
    suffix = f" birthDelta={int(held_mark[8] != named_mark[8])}" if windows else ""
    return f"{prefix} plain=1 low8={mask}" + suffix


def verify_body(body, extent, digest):
    """Validate the exact frozen LF body, not a normalized substitute."""
    require(type(body) is bytes and len(body) == extent, "SOURCE_EXTENT")
    require(b"\r" not in body and body.endswith(b"\n"), "SOURCE_EOL")
    require(hashlib.sha256(body).hexdigest() == digest, "SOURCE_SHA")
    return body


def read_fixed_role(root, role):
    """Read only one exact role; same-handle repeat and EOF, no write."""
    require(role in PINS and root.is_absolute(), "SOURCE_ROLE")
    require(root.resolve(strict=True) == root and plain(root.lstat(), True), "SOURCE_ROOT")
    parts = role.split("/")
    require(all(p not in ("", ".", "..") for p in parts), "SOURCE_ROLE")
    parent = root
    for part in parts[:-1]:
        parent = parent / part
        require(plain(parent.lstat(), True), "SOURCE_CHAIN")
    leaf = parent / parts[-1]
    require(leaf.resolve(strict=True) == leaf, "SOURCE_CHAIN")
    named = leaf.lstat()
    extent, digest = PINS[role]
    require(plain(named, False) and named.st_nlink == 1 and named.st_size == extent, "SOURCE_MARK")
    windows = os.name == "nt"
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(leaf, flags)
    try:
        initial = os.fstat(fd)
        if not plain(initial, False):
            raise ValueError(initial_mark_refusal(role, False, windows=windows))
        held_mark = mark_of(initial, windows)
        named_mark = mark_of(named, windows)
        if not cross_marks_equal(held_mark, named_mark, windows):
            raise ValueError(initial_mark_refusal(role, True, held_mark, named_mark, windows))

        def consume():
            data = bytearray()
            while len(data) < extent:
                chunk = os.read(fd, min(extent - len(data), 65536))
                require(bool(chunk), "SOURCE_EOF")
                data.extend(chunk)
            require(os.read(fd, 1) == b"", "SOURCE_EOF")
            return verify_body(bytes(data), extent, digest)

        first = consume()
        require(os.lseek(fd, 0, os.SEEK_SET) == 0, "SOURCE_SEEK")
        repeated = consume()
        require(
            first == repeated
            and same_view_marks_equal(held_mark, mark_of(os.fstat(fd), windows))
            and same_view_marks_equal(named_mark, mark_of(leaf.lstat(), windows)),
            "SOURCE_REPEAT",
        )
        return first
    finally:
        os.close(fd)


def quoted_edges(bodies):
    """Return exact known textual quotes; no includes are executed."""
    sources = {path for path in bodies if path.endswith((".cpp", ".hpp"))}
    bases = {path.rsplit("/", 1)[-1]: path for path in sources}
    require(len(bases) == len(sources) == 47, "GRAPH_ROSTER")
    result = {}
    for path in sorted(sources):
        includes = re.findall(rb'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', bodies[path], flags=re.MULTILINE)
        names = [name.decode("ascii") for name in includes]
        require(all(name in bases for name in names), "GRAPH_QUOTE")
        result[path] = tuple(bases[name] for name in names)
    return result


def tu_closure(edges):
    """Close the fixed quote graph over the 29 translation units."""
    result = {}
    for path in sorted(edges):
        if not path.endswith(".cpp"):
            continue
        seen = set()
        todo = [path]
        while todo:
            current = todo.pop()
            if current in seen:
                continue
            require(current in edges, "GRAPH_QUOTE")
            seen.add(current)
            todo.extend(edges[current])
        result[path] = frozenset(seen)
    return result


def cmake_inventory(raw):
    """Recognize only this fixed graph's simple textual declarations."""
    text = raw.decode("ascii")
    libraries = tuple(re.findall(r"^add_library\(([^ \n]+) STATIC\b", text, re.MULTILINE))
    contracts = tuple(re.findall(r"^add_executable\(([^ \n]+)", text, re.MULTILINE))
    links = tuple(tuple(body.split()) for body in re.findall(r"^target_link_libraries\(([^)]+)\)", text, re.MULTILINE))
    tests = tuple(re.findall(r"^add_test\(NAME ([^ \n]+)\s+COMMAND ([^ )\n]+)\)", text, re.MULTILINE))
    require((libraries, contracts, links, tests) == (STATIC, CONTRACTS, LINKS, CTEST), "GRAPH_CMAKE")
    guard = "if(NOT FLITZZIP_BUILD_CLEAN_USER_ROOT_SESSION)"
    off = text.index(guard)
    project = text.index("project(FlitzZipCleanUserRoot LANGUAGES NONE)", off)
    ret = text.index("return()", project)
    enable = text.index("enable_language(CXX)", ret)
    require(off < project < ret < enable, "GRAPH_OFF")
    require(text.count("project(FlitzZipCleanUserRoot LANGUAGES NONE)") == 2, "GRAPH_OFF")
    require("add_subdirectory(" not in text and "FetchContent" not in text, "GRAPH_SCOPE")
    return libraries, contracts, links, tests


class CleanUserRootGraphContract(unittest.TestCase):
    """Fixed source roles and neutral graph invariants only."""

    @classmethod
    def setUpClass(cls):
        root = Path(__file__).absolute().parent.parent
        cls.bodies = {path: read_fixed_role(root, path) for path in PINS}

    def test_exact_frozen_roles(self):
        self.assertEqual(len(PINS), 49)
        self.assertEqual(sum(map(len, self.bodies.values())), 1257023)
        self.assertEqual(sum(path.startswith(GROUP) for path in PINS), 44)
        self.assertEqual(sum(path.endswith((".cpp", ".hpp")) for path in PINS), 47)

    def test_closed_quote_graph(self):
        edges = quoted_edges(self.bodies)
        self.assertEqual(edges, dict(QUOTE_EDGES))
        self.assertEqual(sum(map(len, edges.values())), 58)
        closures = tu_closure(edges)
        self.assertEqual(len(closures), 29)
        self.assertEqual(len(set().union(*closures.values())), 47)

    def test_optional_target_graph(self):
        self.assertEqual(cmake_inventory(self.bodies[CONFIG]), (STATIC, CONTRACTS, LINKS, CTEST))

    def test_directed_source_refusal(self):
        extent, digest = PINS[CONFIG]
        original = self.bodies[CONFIG]
        with self.assertRaisesRegex(ValueError, "SOURCE_EXTENT"):
            verify_body(original[:-1], extent, digest)
        with self.assertRaisesRegex(ValueError, "SOURCE_SHA"):
            verify_body(b"X" + original[1:], extent, digest)

        first_role, last_role = tuple(PINS)[0], tuple(PINS)[-1]
        baseline = tuple(range(8))
        prefix = "SOURCE_MARK phase=HELD_INITIAL"
        self.assertEqual(initial_mark_refusal(first_role, False), f"{prefix} ordinal=1 plain=0 low8=UNOBSERVED")
        for bit in range(8):
            changed = baseline[:bit] + (baseline[bit] + 1,) + baseline[bit + 1 :]
            self.assertEqual(
                initial_mark_refusal(first_role, True, baseline, changed),
                f"{prefix} ordinal=1 plain=1 low8={1 << bit}",
            )
        self.assertEqual(
            initial_mark_refusal(last_role, True, baseline, tuple(value + 1 for value in baseline)),
            f"{prefix} ordinal=49 plain=1 low8=255",
        )
        self.assertEqual(
            initial_mark_refusal(first_role, True, baseline, baseline),
            f"{prefix} ordinal=1 plain=1 low8=0",
        )

        old_mark = tuple(range(8))
        named = (*old_mark, 8)
        held = named[:6] + (64,) + named[7:]
        self.assertTrue(cross_marks_equal(named, named, True))
        self.assertTrue(cross_marks_equal(held, named, True))
        for index in (0, 1, 2, 3, 4, 5, 7, 8):
            changed = held[:index] + (held[index] + 1,) + held[index + 1 :]
            self.assertFalse(cross_marks_equal(changed, named, True))
        self.assertTrue(cross_marks_equal(old_mark, old_mark, False))
        for index in range(8):
            changed = old_mark[:index] + (old_mark[index] + 1,) + old_mark[index + 1 :]
            self.assertFalse(cross_marks_equal(changed, old_mark, False))
        for view in (held, named):
            self.assertTrue(same_view_marks_equal(view, view))
            for index in range(9):
                changed = view[:index] + (view[index] + 1,) + view[index + 1 :]
                self.assertFalse(same_view_marks_equal(view, changed))
        self.assertTrue(same_view_marks_equal(old_mark, old_mark))
        for index in range(8):
            changed = old_mark[:index] + (old_mark[index] + 1,) + old_mark[index + 1 :]
            self.assertFalse(same_view_marks_equal(old_mark, changed))
        with self.assertRaisesRegex(ValueError, "SOURCE_MARK_SHAPE"):
            cross_marks_equal(old_mark, named, True)
        with self.assertRaisesRegex(ValueError, "SOURCE_MARK_SHAPE"):
            cross_marks_equal(named, old_mark, False)
        info = SimpleNamespace(
            st_dev=0,
            st_ino=1,
            st_mode=2,
            st_nlink=3,
            st_size=4,
            st_mtime_ns=5,
            st_ctime_ns=6,
            st_file_attributes=7,
        )
        self.assertEqual(mark_of(info, False), old_mark)
        with self.assertRaisesRegex(ValueError, "SOURCE_BIRTHTIME"):
            mark_of(info, True)
        for invalid in (True, "8", 8.0):
            info.st_birthtime_ns = invalid
            with self.assertRaisesRegex(ValueError, "SOURCE_BIRTHTIME"):
                mark_of(info, True)
        info.st_birthtime_ns = 8
        self.assertEqual(mark_of(info, True), named)

        self.assertEqual(
            initial_mark_refusal(first_role, False, windows=True),
            f"{prefix} ordinal=1 plain=0 low8=UNOBSERVED birthDelta=UNOBSERVED",
        )
        self.assertEqual(
            initial_mark_refusal(first_role, True, named, named[:8] + (9,), True),
            f"{prefix} ordinal=1 plain=1 low8=0 birthDelta=1",
        )
        self.assertEqual(
            initial_mark_refusal(first_role, True, held, named[:8] + (9,), True),
            f"{prefix} ordinal=1 plain=1 low8=64 birthDelta=1",
        )

    def test_directed_graph_refusal(self):
        old = b"flitzzip_clean_user_root_source_borrow PUBLIC\n  flitzzip_clean_user_root_session"
        new = b"flitzzip_clean_user_root_source_borrow PUBLIC\n  flitzzip_clean_cli_dispatch"
        original = self.bodies[CONFIG]
        self.assertEqual(original.count(old), 1)
        with self.assertRaisesRegex(ValueError, "GRAPH_CMAKE"):
            cmake_inventory(original.replace(old, new))
        changed = dict(self.bodies)
        path = GROUP + "flzip_user_root_source_borrow.hpp"
        needle = b'#include "flzip_raw_create.hpp"'
        self.assertEqual(changed[path].count(needle), 1)
        changed[path] = changed[path].replace(needle, b'#include "foreign.hpp"')
        with self.assertRaisesRegex(ValueError, "GRAPH_QUOTE"):
            quoted_edges(changed)

        output_link = b"flitzzip_clean_user_root_output_stage PUBLIC\n  flitzzip_clean_user_root_native_records"
        wrong_link = b"flitzzip_clean_user_root_output_stage PUBLIC\n  flitzzip_clean_cli_raw_model"
        self.assertEqual(original.count(output_link), 1)
        with self.assertRaisesRegex(ValueError, "GRAPH_CMAKE"):
            cmake_inventory(original.replace(output_link, wrong_link))
        changed = dict(self.bodies)
        output_header = GROUP + "flzip_user_root_output_stage.hpp"
        self.assertEqual(changed[output_header].count(needle), 1)
        changed[output_header] = changed[output_header].replace(needle, b'#include "foreign.hpp"')
        with self.assertRaisesRegex(ValueError, "GRAPH_QUOTE"):
            quoted_edges(changed)

        handoff_link = b"flitzzip_clean_user_root_create_handoff PUBLIC\n  flitzzip_clean_user_root_source_borrow"
        wrong_handoff = b"flitzzip_clean_user_root_create_handoff PUBLIC\n  flitzzip_clean_cli_dispatch"
        self.assertEqual(original.count(handoff_link), 1)
        with self.assertRaisesRegex(ValueError, "GRAPH_CMAKE"):
            cmake_inventory(original.replace(handoff_link, wrong_handoff))
        changed = dict(self.bodies)
        join_fixture = GROUP + "flzip_user_root_join_fixture.hpp"
        join_needle = b'#include "flzip_user_root_join_records.hpp"'
        self.assertEqual(changed[join_fixture].count(join_needle), 1)
        changed[join_fixture] = changed[join_fixture].replace(join_needle, b'#include "foreign.hpp"')
        with self.assertRaisesRegex(ValueError, "GRAPH_QUOTE"):
            quoted_edges(changed)

        reader_link = b"flitzzip_clean_user_root_archive_reader PUBLIC\n  flitzzip_clean_user_root_native_records"
        wrong_reader = b"flitzzip_clean_user_root_archive_reader PUBLIC\n  flitzzip_clean_user_root_output_stage"
        self.assertEqual(original.count(reader_link), 1)
        with self.assertRaisesRegex(ValueError, "GRAPH_CMAKE"):
            cmake_inventory(original.replace(reader_link, wrong_reader))
        changed = dict(self.bodies)
        reader_header = GROUP + "flzip_user_root_archive_reader.hpp"
        reader_needle = b'#include "flzip_clean_cli.hpp"'
        self.assertEqual(changed[reader_header].count(reader_needle), 1)
        changed[reader_header] = changed[reader_header].replace(reader_needle, b'#include "foreign.hpp"')
        with self.assertRaisesRegex(ValueError, "GRAPH_QUOTE"):
            quoted_edges(changed)
