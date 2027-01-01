"""Invented local exact review refusal and integration controls, no production alert IDs."""

import copy
import json
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from tools import semgrep_findings as gate
from tools import semgrep_local_exact_review as local

# This entire fixture was frozen before test source. Its numeric associations
# 101-104 are invented only; they never enter a repository decision or dashboard.
FIXTURE = (
    '{\n  "current_commit": "ffffffffffffffffffffffffffffffffffffffff",\n  "historic": [\n    {\n      "alert": "'
    '101",\n      "category": "semgrep",\n      "end_column": "3",\n      "end_line": "1",\n      "path": "tools/'
    'local_exact_review_fixture_source_00.py",\n      "repository": "strmt7/FlitzZip",\n      "rule": "python.lan'
    'g.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "start_column": "1",\n      "start'
    '_line": "1",\n      "tool": "Semgrep OSS",\n      "version": "1.185.0"\n    },\n    {\n      "alert": "102",'
    '\n      "category": "semgrep",\n      "end_column": "3",\n      "end_line": "2",\n      "path": "tools/local'
    '_exact_review_fixture_source_01.py",\n      "repository": "strmt7/FlitzZip",\n      "rule": "python.lang.sec'
    'urity.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "start_column": "1",\n      "start_line'
    '": "2",\n      "tool": "Semgrep OSS",\n      "version": "1.185.0"\n    },\n    {\n      "alert": "103",\n   '
    '   "category": "semgrep",\n      "end_column": "3",\n      "end_line": "3",\n      "path": "tools/local_exac'
    't_review_fixture_source_02.py",\n      "repository": "strmt7/FlitzZip",\n      "rule": "python.lang.security'
    '.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "start_column": "1",\n      "start_line": "3'
    '",\n      "tool": "Semgrep OSS",\n      "version": "1.185.0"\n    },\n    {\n      "alert": "104",\n      "c'
    'ategory": "semgrep",\n      "end_column": "3",\n      "end_line": "4",\n      "path": "tools/local_exact_rev'
    'iew_fixture_source_03.py",\n      "repository": "strmt7/FlitzZip",\n      "rule": "python.lang.security.inse'
    'cure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "start_column": "1",\n      "start_line": "4",\n '
    '     "tool": "Semgrep OSS",\n      "version": "1.185.0"\n    }\n  ],\n  "keys": [\n    [\n      "python.lang'
    '.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_s'
    'ource_00.py",\n      1,\n      1,\n      1,\n      3\n    ],\n    [\n      "python.lang.security.insecure-ha'
    'sh-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_01.py",\n      '
    '2,\n      1,\n      2,\n      3\n    ],\n    [\n      "python.lang.security.insecure-hash-algorithms.insecur'
    'e-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_02.py",\n      3,\n      1,\n      3'
    ',\n      3\n    ],\n    [\n      "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1'
    '",\n      "tools/local_exact_review_fixture_source_03.py",\n      4,\n      1,\n      4,\n      3\n    ],\n '
    '   [\n      "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/loca'
    'l_exact_review_fixture_source_04.py",\n      5,\n      1,\n      5,\n      3\n    ],\n    [\n      "python.l'
    'ang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixtur'
    'e_source_05.py",\n      6,\n      1,\n      6,\n      3\n    ],\n    [\n      "python.lang.security.insecure'
    '-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_06.py",\n   '
    '   7,\n      1,\n      7,\n      3\n    ],\n    [\n      "python.lang.security.insecure-hash-algorithms.inse'
    'cure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_07.py",\n      8,\n      1,\n    '
    '  8,\n      3\n    ],\n    [\n      "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-s'
    'ha1",\n      "tools/local_exact_review_fixture_source_08.py",\n      9,\n      1,\n      9,\n      3\n    ],'
    '\n    [\n      "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/l'
    'ocal_exact_review_fixture_source_09.py",\n      10,\n      1,\n      10,\n      3\n    ]\n  ],\n  "observed"'
    ': [\n    [\n      "f226de0abfb9d74b882ea59f05d3441085896139b73c43c69d1dd0e6117dafd4",\n      "python.lang.se'
    'curity.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_sour'
    'ce_00.py",\n      1,\n      1,\n      1,\n      3,\n      "9c30890178dbe82ff002a0bb12751fb09d61bdac08bda2102'
    '2ff0669d67e87f0",\n      101,\n      [\n        "docs/security-reviews/semgrep-native-git-sha1-local-exact-2'
    '026-12-30.md",\n        "tools/local_exact_review_fixture_context.py",\n        "tools/local_exact_review_fi'
    'xture_scanner.py",\n        "tools/local_exact_review_fixture_source_00.py"\n      ]\n    ],\n    [\n      "'
    'f760ff0656892da0c469d0086902dd31c06684dde6f48d1b2e34b532a1f63f6e",\n      "python.lang.security.insecure-has'
    'h-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_01.py",\n      2'
    ',\n      1,\n      2,\n      3,\n      "b23ddc0609d11809a59829cd4908dede4ac1f5617ed6107b42448343f3b4d2b9",\n'
    '      102,\n      [\n        "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n   '
    '     "tools/local_exact_review_fixture_context.py",\n        "tools/local_exact_review_fixture_scanner.py",'
    '\n        "tools/local_exact_review_fixture_source_01.py"\n      ]\n    ],\n    [\n      "28852daec748063e20'
    'cd1925e39d686444cd75791a7cf0e2f2f463b7f17d5e40",\n      "python.lang.security.insecure-hash-algorithms.insec'
    'ure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_02.py",\n      3,\n      1,\n     '
    ' 3,\n      3,\n      "5af4b4eb5319e315eb5e19e76cca1978802ecef20344fc067c0349757f0bd2ee",\n      103,\n      '
    '[\n        "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n        "tools/local_'
    'exact_review_fixture_context.py",\n        "tools/local_exact_review_fixture_scanner.py",\n        "tools/lo'
    'cal_exact_review_fixture_source_02.py"\n      ]\n    ],\n    [\n      "23dda9ccbcac9d927d0fcd915dbed007bafd1'
    'b13c479da950164270c53fee338",\n      "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-'
    'sha1",\n      "tools/local_exact_review_fixture_source_03.py",\n      4,\n      1,\n      4,\n      3,\n    '
    '  "d883e267838c7df2e9103dbf9ca6bc373a8c5d79058be7893f93c3fc87eb6571",\n      104,\n      [\n        "docs/se'
    'curity-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n        "tools/local_exact_review_fixtur'
    'e_context.py",\n        "tools/local_exact_review_fixture_scanner.py",\n        "tools/local_exact_review_fi'
    'xture_source_03.py"\n      ]\n    ],\n    [\n      "88c675e32112c82e8afc0429c50d365049dcd14edac306aa8a0a3190'
    '9a794a46",\n      "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tool'
    's/local_exact_review_fixture_source_04.py",\n      5,\n      1,\n      5,\n      3,\n      "6c35823e163c3d8e'
    'b8bd22d7f6bdbc4801002711aec56d37378d505de3eac25d",\n      null,\n      [\n        "docs/security-reviews/sem'
    'grep-native-git-sha1-local-exact-2026-12-30.md",\n        "tools/local_exact_review_fixture_context.py",\n  '
    '      "tools/local_exact_review_fixture_scanner.py",\n        "tools/local_exact_review_fixture_source_04.py'
    '"\n      ]\n    ],\n    [\n      "5ce4abb164abc048bfc86c09ab0cf2878592cabfcbcf0a626b44a67473c76878",\n      '
    '"python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_revi'
    'ew_fixture_source_05.py",\n      6,\n      1,\n      6,\n      3,\n      "f29812aacc2ebfcdf25b858f43d4548c34'
    'a078ce84f2868e33c222af0ebe0253",\n      null,\n      [\n        "docs/security-reviews/semgrep-native-git-sh'
    'a1-local-exact-2026-12-30.md",\n        "tools/local_exact_review_fixture_context.py",\n        "tools/local'
    '_exact_review_fixture_scanner.py",\n        "tools/local_exact_review_fixture_source_05.py"\n      ]\n    ],'
    '\n    [\n      "1fc6cc42f77e6842452ed8b3bd94cd59fe27f6099ddfdb5694de33c18718a117",\n      "python.lang.secur'
    'ity.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_'
    '06.py",\n      7,\n      1,\n      7,\n      3,\n      "7bac56f2925cb7448f066cb06e34d311bb4b9ba25b9b96b236ef'
    '5855aadb488c",\n      null,\n      [\n        "docs/security-reviews/semgrep-native-git-sha1-local-exact-202'
    '6-12-30.md",\n        "tools/local_exact_review_fixture_context.py",\n        "tools/local_exact_review_fixt'
    'ure_scanner.py",\n        "tools/local_exact_review_fixture_source_06.py"\n      ]\n    ],\n    [\n      "f6'
    '69d42dde7785d797e278a5801ea9b73cffde00f54247e951b6f89af1a0c3fe",\n      "python.lang.security.insecure-hash-'
    'algorithms.insecure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_07.py",\n      8,'
    '\n      1,\n      8,\n      3,\n      "ca4329293c518d90467381fd5ac9c75f83780e7bbfd47cbbf5244dd1cbf2e738",\n '
    '     null,\n      [\n        "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n   '
    '     "tools/local_exact_review_fixture_context.py",\n        "tools/local_exact_review_fixture_scanner.py",'
    '\n        "tools/local_exact_review_fixture_source_07.py"\n      ]\n    ],\n    [\n      "9639cd959c72f94ba3'
    '88a356d348b674eb57bab44cfa39668772ebbb3536d70e",\n      "python.lang.security.insecure-hash-algorithms.insec'
    'ure-hash-algorithm-sha1",\n      "tools/local_exact_review_fixture_source_08.py",\n      9,\n      1,\n     '
    ' 9,\n      3,\n      "651571e418f9a9eab94aa7f7c49e46f410899aeac5ad2637dcb2eea6f7de78bc",\n      null,\n     '
    ' [\n        "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n        "tools/local'
    '_exact_review_fixture_context.py",\n        "tools/local_exact_review_fixture_scanner.py",\n        "tools/l'
    'ocal_exact_review_fixture_source_08.py"\n      ]\n    ],\n    [\n      "03f56c44c4019c62e4f597f522a84882f65d'
    '5cf7774028c53dbd7b420eb3c455",\n      "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm'
    '-sha1",\n      "tools/local_exact_review_fixture_source_09.py",\n      10,\n      1,\n      10,\n      3,\n '
    '     "9526b6cd2dc07b1b899e65d47d311a4ff03d9a5d8427b3c7e47e0bff36e8ac97",\n      null,\n      [\n        "doc'
    's/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n        "tools/local_exact_review_fi'
    'xture_context.py",\n        "tools/local_exact_review_fixture_scanner.py",\n        "tools/local_exact_revie'
    'w_fixture_source_09.py"\n      ]\n    ]\n  ],\n  "policy": {\n    "category": "semgrep",\n    "observed": {'
    '\n      "commit": "85abc07261283b70ca3ffe606e427fdae9bc7eb8",\n      "count": 10,\n      "job": 163295771901'
    ',\n      "receipt_sha256": "b503604cd8daf49271c256f9c50cab94888f4943e89bc75fff864d2e1f46bebc"\n    },\n    "'
    'repository": "strmt7/FlitzZip",\n    "rows": [\n      {\n        "context_paths": [\n          "docs/securit'
    'y-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n          "tools/local_exact_review_fixture_c'
    'ontext.py",\n          "tools/local_exact_review_fixture_scanner.py",\n          "tools/local_exact_review_f'
    'ixture_source_09.py"\n        ],\n        "context_pins": {\n          "docs/security-reviews/semgrep-native'
    '-git-sha1-local-exact-2026-12-30.md": [\n            "100644",\n            1180,\n            "089242714c55'
    '075c15cfd7462cbf0ebb8ea514fbd268e989c1102d6e451ac7b8",\n            "1bec9123f337283bd5a302524d4f9e1bfbae429'
    '7"\n          ],\n          "tools/local_exact_review_fixture_context.py": [\n            "100644",\n       '
    '     24,\n            "f116bac2825b952d7133a8e53fd4d6146407e939cf9dbeca2c4809b6442e0617",\n            "bd61'
    '63c57bfeccfacade73c93c4836d7b0cbcf30"\n          ],\n          "tools/local_exact_review_fixture_scanner.py"'
    ': [\n            "100644",\n            32,\n            "712e8a1437d403817eac3c4cf1d23fb50adb504b1ae385844c'
    '261fc8c22f8741",\n            "9e2735d3917f5e06c1c325a2465499cc440dec63"\n          ],\n          "tools/loc'
    'al_exact_review_fixture_source_09.py": [\n            "100644",\n            27,\n            "9526b6cd2dc07'
    'b1b899e65d47d311a4ff03d9a5d8427b3c7e47e0bff36e8ac97",\n            "d2857d48ed83631773a2288ae4d3e3da7c2fb5bd'
    '"\n          ]\n        },\n        "context_sha256": "c12e6f0b81c7a46f0643d06d27bc6b57bad548688218fdb28ba5b'
    '39a514135f7",\n        "end_column": 3,\n        "end_line": 10,\n        "evidence": "docs/security-reviews'
    "/semgrep-native-git-sha1-local-exact-2026-12-30.md#local-03f56c44c4019c62e4f597f522a84882f65d5cf7774028c53db"
    'd7b420eb3c455",\n        "historical_ledger_id": null,\n        "id": "03f56c44c4019c62e4f597f522a84882f65d5'
    'cf7774028c53dbd7b420eb3c455",\n        "path": "tools/local_exact_review_fixture_source_09.py",\n        "re'
    'ason": "NONSECURITY_GIT_NATIVE_ADDRESS",\n        "rule": "python.lang.security.insecure-hash-algorithms.ins'
    'ecure-hash-algorithm-sha1",\n        "source_sha256": "9526b6cd2dc07b1b899e65d47d311a4ff03d9a5d8427b3c7e47e0'
    'bff36e8ac97",\n        "start_column": 1,\n        "start_line": 10\n      },\n      {\n        "context_pat'
    'hs": [\n          "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n          "too'
    'ls/local_exact_review_fixture_context.py",\n          "tools/local_exact_review_fixture_scanner.py",\n      '
    '    "tools/local_exact_review_fixture_source_06.py"\n        ],\n        "context_pins": {\n          "docs/'
    'security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md": [\n            "100644",\n            1'
    '180,\n            "089242714c55075c15cfd7462cbf0ebb8ea514fbd268e989c1102d6e451ac7b8",\n            "1bec9123'
    'f337283bd5a302524d4f9e1bfbae4297"\n          ],\n          "tools/local_exact_review_fixture_context.py": ['
    '\n            "100644",\n            24,\n            "f116bac2825b952d7133a8e53fd4d6146407e939cf9dbeca2c480'
    '9b6442e0617",\n            "bd6163c57bfeccfacade73c93c4836d7b0cbcf30"\n          ],\n          "tools/local_'
    'exact_review_fixture_scanner.py": [\n            "100644",\n            32,\n            "712e8a1437d403817e'
    'ac3c4cf1d23fb50adb504b1ae385844c261fc8c22f8741",\n            "9e2735d3917f5e06c1c325a2465499cc440dec63"\n  '
    '        ],\n          "tools/local_exact_review_fixture_source_06.py": [\n            "100644",\n           '
    ' 27,\n            "7bac56f2925cb7448f066cb06e34d311bb4b9ba25b9b96b236ef5855aadb488c",\n            "84ab6f84'
    '22463faf6f90cd54fa632c906207ef12"\n          ]\n        },\n        "context_sha256": "a953b48b855af884c9582'
    '10b62799b2527a388cc79e1e776bd8087a92c812605",\n        "end_column": 3,\n        "end_line": 7,\n        "ev'
    'idence": "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md#local-1fc6cc42f77e6842452e'
    'd8b3bd94cd59fe27f6099ddfdb5694de33c18718a117",\n        "historical_ledger_id": null,\n        "id": "1fc6cc'
    '42f77e6842452ed8b3bd94cd59fe27f6099ddfdb5694de33c18718a117",\n        "path": "tools/local_exact_review_fixt'
    'ure_source_06.py",\n        "reason": "NONSECURITY_GIT_NATIVE_ADDRESS",\n        "rule": "python.lang.securi'
    'ty.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n        "source_sha256": "7bac56f2925cb7448f066c'
    'b06e34d311bb4b9ba25b9b96b236ef5855aadb488c",\n        "start_column": 1,\n        "start_line": 7\n      },'
    '\n      {\n        "context_paths": [\n          "docs/security-reviews/semgrep-native-git-sha1-local-exact-'
    '2026-12-30.md",\n          "tools/local_exact_review_fixture_context.py",\n          "tools/local_exact_revi'
    'ew_fixture_scanner.py",\n          "tools/local_exact_review_fixture_source_03.py"\n        ],\n        "con'
    'text_pins": {\n          "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md": [\n     '
    '       "100644",\n            1180,\n            "089242714c55075c15cfd7462cbf0ebb8ea514fbd268e989c1102d6e45'
    '1ac7b8",\n            "1bec9123f337283bd5a302524d4f9e1bfbae4297"\n          ],\n          "tools/local_exact'
    '_review_fixture_context.py": [\n            "100644",\n            24,\n            "f116bac2825b952d7133a8e'
    '53fd4d6146407e939cf9dbeca2c4809b6442e0617",\n            "bd6163c57bfeccfacade73c93c4836d7b0cbcf30"\n       '
    '   ],\n          "tools/local_exact_review_fixture_scanner.py": [\n            "100644",\n            32,\n '
    '           "712e8a1437d403817eac3c4cf1d23fb50adb504b1ae385844c261fc8c22f8741",\n            "9e2735d3917f5e0'
    '6c1c325a2465499cc440dec63"\n          ],\n          "tools/local_exact_review_fixture_source_03.py": [\n    '
    '        "100644",\n            27,\n            "d883e267838c7df2e9103dbf9ca6bc373a8c5d79058be7893f93c3fc87e'
    'b6571",\n            "dac2417f8b900f11fcce77a8acc0e08ae4b5c295"\n          ]\n        },\n        "context_s'
    'ha256": "02c4cc0aeeebf21122cc0582c78cedffc01bca8fd369b672ecab0f3eed38d41b",\n        "end_column": 3,\n     '
    '   "end_line": 4,\n        "evidence": "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30'
    '.md#local-23dda9ccbcac9d927d0fcd915dbed007bafd1b13c479da950164270c53fee338",\n        "historical_ledger_id"'
    ': 104,\n        "id": "23dda9ccbcac9d927d0fcd915dbed007bafd1b13c479da950164270c53fee338",\n        "path": "'
    'tools/local_exact_review_fixture_source_03.py",\n        "reason": "NONSECURITY_GIT_NATIVE_ADDRESS",\n      '
    '  "rule": "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n        "source_sha'
    '256": "d883e267838c7df2e9103dbf9ca6bc373a8c5d79058be7893f93c3fc87eb6571",\n        "start_column": 1,\n     '
    '   "start_line": 4\n      },\n      {\n        "context_paths": [\n          "docs/security-reviews/semgrep-'
    'native-git-sha1-local-exact-2026-12-30.md",\n          "tools/local_exact_review_fixture_context.py",\n     '
    '     "tools/local_exact_review_fixture_scanner.py",\n          "tools/local_exact_review_fixture_source_02.p'
    'y"\n        ],\n        "context_pins": {\n          "docs/security-reviews/semgrep-native-git-sha1-local-ex'
    'act-2026-12-30.md": [\n            "100644",\n            1180,\n            "089242714c55075c15cfd7462cbf0e'
    'bb8ea514fbd268e989c1102d6e451ac7b8",\n            "1bec9123f337283bd5a302524d4f9e1bfbae4297"\n          ],\n'
    '          "tools/local_exact_review_fixture_context.py": [\n            "100644",\n            24,\n        '
    '    "f116bac2825b952d7133a8e53fd4d6146407e939cf9dbeca2c4809b6442e0617",\n            "bd6163c57bfeccfacade73'
    'c93c4836d7b0cbcf30"\n          ],\n          "tools/local_exact_review_fixture_scanner.py": [\n            "'
    '100644",\n            32,\n            "712e8a1437d403817eac3c4cf1d23fb50adb504b1ae385844c261fc8c22f8741",\n'
    '            "9e2735d3917f5e06c1c325a2465499cc440dec63"\n          ],\n          "tools/local_exact_review_fi'
    'xture_source_02.py": [\n            "100644",\n            27,\n            "5af4b4eb5319e315eb5e19e76cca197'
    '8802ecef20344fc067c0349757f0bd2ee",\n            "03a2384a0d2fd6b2781b91d0a2d68761084406b6"\n          ]\n  '
    '      },\n        "context_sha256": "77c837243ef09a5727d6370ca7afb0155980b94f71bc0c04a84ec5ddbf69beb4",\n   '
    '     "end_column": 3,\n        "end_line": 3,\n        "evidence": "docs/security-reviews/semgrep-native-git'
    '-sha1-local-exact-2026-12-30.md#local-28852daec748063e20cd1925e39d686444cd75791a7cf0e2f2f463b7f17d5e40",\n  '
    '      "historical_ledger_id": 103,\n        "id": "28852daec748063e20cd1925e39d686444cd75791a7cf0e2f2f463b7f'
    '17d5e40",\n        "path": "tools/local_exact_review_fixture_source_02.py",\n        "reason": "NONSECURITY_'
    'GIT_NATIVE_ADDRESS",\n        "rule": "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm'
    '-sha1",\n        "source_sha256": "5af4b4eb5319e315eb5e19e76cca1978802ecef20344fc067c0349757f0bd2ee",\n     '
    '   "start_column": 1,\n        "start_line": 3\n      },\n      {\n        "context_paths": [\n          "do'
    'cs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n          "tools/local_exact_review'
    '_fixture_context.py",\n          "tools/local_exact_review_fixture_scanner.py",\n          "tools/local_exac'
    't_review_fixture_source_05.py"\n        ],\n        "context_pins": {\n          "docs/security-reviews/semg'
    'rep-native-git-sha1-local-exact-2026-12-30.md": [\n            "100644",\n            1180,\n            "08'
    '9242714c55075c15cfd7462cbf0ebb8ea514fbd268e989c1102d6e451ac7b8",\n            "1bec9123f337283bd5a302524d4f9'
    'e1bfbae4297"\n          ],\n          "tools/local_exact_review_fixture_context.py": [\n            "100644"'
    ',\n            24,\n            "f116bac2825b952d7133a8e53fd4d6146407e939cf9dbeca2c4809b6442e0617",\n       '
    '     "bd6163c57bfeccfacade73c93c4836d7b0cbcf30"\n          ],\n          "tools/local_exact_review_fixture_s'
    'canner.py": [\n            "100644",\n            32,\n            "712e8a1437d403817eac3c4cf1d23fb50adb504b'
    '1ae385844c261fc8c22f8741",\n            "9e2735d3917f5e06c1c325a2465499cc440dec63"\n          ],\n          '
    '"tools/local_exact_review_fixture_source_05.py": [\n            "100644",\n            27,\n            "f29'
    '812aacc2ebfcdf25b858f43d4548c34a078ce84f2868e33c222af0ebe0253",\n            "6ad456bd038eb826cef8ca1f206659'
    'd5b0e3e240"\n          ]\n        },\n        "context_sha256": "6fa6d53471209ad91ad6d0a93e0eb327ef893815fb1'
    '0352418815075fd6d95da",\n        "end_column": 3,\n        "end_line": 6,\n        "evidence": "docs/securit'
    "y-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md#local-5ce4abb164abc048bfc86c09ab0cf2878592cabfcb"
    'cf0a626b44a67473c76878",\n        "historical_ledger_id": null,\n        "id": "5ce4abb164abc048bfc86c09ab0c'
    'f2878592cabfcbcf0a626b44a67473c76878",\n        "path": "tools/local_exact_review_fixture_source_05.py",\n  '
    '      "reason": "NONSECURITY_GIT_NATIVE_ADDRESS",\n        "rule": "python.lang.security.insecure-hash-algor'
    'ithms.insecure-hash-algorithm-sha1",\n        "source_sha256": "f29812aacc2ebfcdf25b858f43d4548c34a078ce84f2'
    '868e33c222af0ebe0253",\n        "start_column": 1,\n        "start_line": 6\n      },\n      {\n        "con'
    'text_paths": [\n          "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n      '
    '    "tools/local_exact_review_fixture_context.py",\n          "tools/local_exact_review_fixture_scanner.py",'
    '\n          "tools/local_exact_review_fixture_source_04.py"\n        ],\n        "context_pins": {\n        '
    '  "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md": [\n            "100644",\n     '
    '       1180,\n            "089242714c55075c15cfd7462cbf0ebb8ea514fbd268e989c1102d6e451ac7b8",\n            "'
    '1bec9123f337283bd5a302524d4f9e1bfbae4297"\n          ],\n          "tools/local_exact_review_fixture_context'
    '.py": [\n            "100644",\n            24,\n            "f116bac2825b952d7133a8e53fd4d6146407e939cf9dbe'
    'ca2c4809b6442e0617",\n            "bd6163c57bfeccfacade73c93c4836d7b0cbcf30"\n          ],\n          "tools'
    '/local_exact_review_fixture_scanner.py": [\n            "100644",\n            32,\n            "712e8a1437d'
    '403817eac3c4cf1d23fb50adb504b1ae385844c261fc8c22f8741",\n            "9e2735d3917f5e06c1c325a2465499cc440dec'
    '63"\n          ],\n          "tools/local_exact_review_fixture_source_04.py": [\n            "100644",\n    '
    '        27,\n            "6c35823e163c3d8eb8bd22d7f6bdbc4801002711aec56d37378d505de3eac25d",\n            "f'
    'c290c459eb109aadfc1e98e7647d948570db2c1"\n          ]\n        },\n        "context_sha256": "fedd63b02f4194'
    '1b7de7c75d41a887cbc5b304c929f456488965ec5f77b646a5",\n        "end_column": 3,\n        "end_line": 5,\n    '
    '    "evidence": "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md#local-88c675e32112c'
    '82e8afc0429c50d365049dcd14edac306aa8a0a31909a794a46",\n        "historical_ledger_id": null,\n        "id": '
    '"88c675e32112c82e8afc0429c50d365049dcd14edac306aa8a0a31909a794a46",\n        "path": "tools/local_exact_revi'
    'ew_fixture_source_04.py",\n        "reason": "NONSECURITY_GIT_NATIVE_ADDRESS",\n        "rule": "python.lang'
    '.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n        "source_sha256": "6c35823e163c3d8'
    'eb8bd22d7f6bdbc4801002711aec56d37378d505de3eac25d",\n        "start_column": 1,\n        "start_line": 5\n  '
    '    },\n      {\n        "context_paths": [\n          "docs/security-reviews/semgrep-native-git-sha1-local-'
    'exact-2026-12-30.md",\n          "tools/local_exact_review_fixture_context.py",\n          "tools/local_exac'
    't_review_fixture_scanner.py",\n          "tools/local_exact_review_fixture_source_08.py"\n        ],\n      '
    '  "context_pins": {\n          "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md": ['
    '\n            "100644",\n            1180,\n            "089242714c55075c15cfd7462cbf0ebb8ea514fbd268e989c11'
    '02d6e451ac7b8",\n            "1bec9123f337283bd5a302524d4f9e1bfbae4297"\n          ],\n          "tools/loca'
    'l_exact_review_fixture_context.py": [\n            "100644",\n            24,\n            "f116bac2825b952d'
    '7133a8e53fd4d6146407e939cf9dbeca2c4809b6442e0617",\n            "bd6163c57bfeccfacade73c93c4836d7b0cbcf30"\n'
    '          ],\n          "tools/local_exact_review_fixture_scanner.py": [\n            "100644",\n           '
    ' 32,\n            "712e8a1437d403817eac3c4cf1d23fb50adb504b1ae385844c261fc8c22f8741",\n            "9e2735d3'
    '917f5e06c1c325a2465499cc440dec63"\n          ],\n          "tools/local_exact_review_fixture_source_08.py": '
    '[\n            "100644",\n            27,\n            "651571e418f9a9eab94aa7f7c49e46f410899aeac5ad2637dcb2'
    'eea6f7de78bc",\n            "73bc71d2e65f7cc9172d53bae07f25c2b7c34281"\n          ]\n        },\n        "co'
    'ntext_sha256": "d58d0df1d718c71ca4e6a167bf15503821c90e1415c4a5d6cb8bc9a2d4b64235",\n        "end_column": 3,'
    '\n        "end_line": 9,\n        "evidence": "docs/security-reviews/semgrep-native-git-sha1-local-exact-202'
    '6-12-30.md#local-9639cd959c72f94ba388a356d348b674eb57bab44cfa39668772ebbb3536d70e",\n        "historical_led'
    'ger_id": null,\n        "id": "9639cd959c72f94ba388a356d348b674eb57bab44cfa39668772ebbb3536d70e",\n        "'
    'path": "tools/local_exact_review_fixture_source_08.py",\n        "reason": "NONSECURITY_GIT_NATIVE_ADDRESS",'
    '\n        "rule": "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n        "so'
    'urce_sha256": "651571e418f9a9eab94aa7f7c49e46f410899aeac5ad2637dcb2eea6f7de78bc",\n        "start_column": 1'
    ',\n        "start_line": 9\n      },\n      {\n        "context_paths": [\n          "docs/security-reviews/'
    'semgrep-native-git-sha1-local-exact-2026-12-30.md",\n          "tools/local_exact_review_fixture_context.py"'
    ',\n          "tools/local_exact_review_fixture_scanner.py",\n          "tools/local_exact_review_fixture_sou'
    'rce_00.py"\n        ],\n        "context_pins": {\n          "docs/security-reviews/semgrep-native-git-sha1-'
    'local-exact-2026-12-30.md": [\n            "100644",\n            1180,\n            "089242714c55075c15cfd7'
    '462cbf0ebb8ea514fbd268e989c1102d6e451ac7b8",\n            "1bec9123f337283bd5a302524d4f9e1bfbae4297"\n      '
    '    ],\n          "tools/local_exact_review_fixture_context.py": [\n            "100644",\n            24,\n'
    '            "f116bac2825b952d7133a8e53fd4d6146407e939cf9dbeca2c4809b6442e0617",\n            "bd6163c57bfecc'
    'facade73c93c4836d7b0cbcf30"\n          ],\n          "tools/local_exact_review_fixture_scanner.py": [\n     '
    '       "100644",\n            32,\n            "712e8a1437d403817eac3c4cf1d23fb50adb504b1ae385844c261fc8c22f'
    '8741",\n            "9e2735d3917f5e06c1c325a2465499cc440dec63"\n          ],\n          "tools/local_exact_r'
    'eview_fixture_source_00.py": [\n            "100644",\n            27,\n            "9c30890178dbe82ff002a0b'
    'b12751fb09d61bdac08bda21022ff0669d67e87f0",\n            "59377e9f2ee770f3880ea469b8eb1ade20c83465"\n       '
    '   ]\n        },\n        "context_sha256": "4b4c41cc3820c4ee0a20c1f1736756624ed662dd06ba1c1b41b097cd4218c94'
    'b",\n        "end_column": 3,\n        "end_line": 1,\n        "evidence": "docs/security-reviews/semgrep-na'
    "tive-git-sha1-local-exact-2026-12-30.md#local-f226de0abfb9d74b882ea59f05d3441085896139b73c43c69d1dd0e6117daf"
    'd4",\n        "historical_ledger_id": 101,\n        "id": "f226de0abfb9d74b882ea59f05d3441085896139b73c43c69'
    'd1dd0e6117dafd4",\n        "path": "tools/local_exact_review_fixture_source_00.py",\n        "reason": "NONS'
    'ECURITY_GIT_NATIVE_ADDRESS",\n        "rule": "python.lang.security.insecure-hash-algorithms.insecure-hash-a'
    'lgorithm-sha1",\n        "source_sha256": "9c30890178dbe82ff002a0bb12751fb09d61bdac08bda21022ff0669d67e87f0"'
    ',\n        "start_column": 1,\n        "start_line": 1\n      },\n      {\n        "context_paths": [\n     '
    '     "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",\n          "tools/local_exac'
    't_review_fixture_context.py",\n          "tools/local_exact_review_fixture_scanner.py",\n          "tools/lo'
    'cal_exact_review_fixture_source_07.py"\n        ],\n        "context_pins": {\n          "docs/security-revi'
    'ews/semgrep-native-git-sha1-local-exact-2026-12-30.md": [\n            "100644",\n            1180,\n       '
    '     "089242714c55075c15cfd7462cbf0ebb8ea514fbd268e989c1102d6e451ac7b8",\n            "1bec9123f337283bd5a30'
    '2524d4f9e1bfbae4297"\n          ],\n          "tools/local_exact_review_fixture_context.py": [\n            '
    '"100644",\n            24,\n            "f116bac2825b952d7133a8e53fd4d6146407e939cf9dbeca2c4809b6442e0617",'
    '\n            "bd6163c57bfeccfacade73c93c4836d7b0cbcf30"\n          ],\n          "tools/local_exact_review_'
    'fixture_scanner.py": [\n            "100644",\n            32,\n            "712e8a1437d403817eac3c4cf1d23fb'
    '50adb504b1ae385844c261fc8c22f8741",\n            "9e2735d3917f5e06c1c325a2465499cc440dec63"\n          ],\n '
    '         "tools/local_exact_review_fixture_source_07.py": [\n            "100644",\n            27,\n       '
    '     "ca4329293c518d90467381fd5ac9c75f83780e7bbfd47cbbf5244dd1cbf2e738",\n            "8d3e470d890349f730a37'
    'd128eddcf0c5fe7229e"\n          ]\n        },\n        "context_sha256": "e6805a8f647e18c287ea14bf6ef2a63dea'
    '97c74e90dfe85833d5986219b3f259",\n        "end_column": 3,\n        "end_line": 8,\n        "evidence": "doc'
    "s/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md#local-f669d42dde7785d797e278a5801ea9b73"
    'cffde00f54247e951b6f89af1a0c3fe",\n        "historical_ledger_id": null,\n        "id": "f669d42dde7785d797e'
    '278a5801ea9b73cffde00f54247e951b6f89af1a0c3fe",\n        "path": "tools/local_exact_review_fixture_source_07'
    '.py",\n        "reason": "NONSECURITY_GIT_NATIVE_ADDRESS",\n        "rule": "python.lang.security.insecure-h'
    'ash-algorithms.insecure-hash-algorithm-sha1",\n        "source_sha256": "ca4329293c518d90467381fd5ac9c75f837'
    '80e7bbfd47cbbf5244dd1cbf2e738",\n        "start_column": 1,\n        "start_line": 8\n      },\n      {\n   '
    '     "context_paths": [\n          "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md"'
    ',\n          "tools/local_exact_review_fixture_context.py",\n          "tools/local_exact_review_fixture_sca'
    'nner.py",\n          "tools/local_exact_review_fixture_source_01.py"\n        ],\n        "context_pins": {'
    '\n          "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md": [\n            "10064'
    '4",\n            1180,\n            "089242714c55075c15cfd7462cbf0ebb8ea514fbd268e989c1102d6e451ac7b8",\n   '
    '         "1bec9123f337283bd5a302524d4f9e1bfbae4297"\n          ],\n          "tools/local_exact_review_fixtu'
    're_context.py": [\n            "100644",\n            24,\n            "f116bac2825b952d7133a8e53fd4d6146407'
    'e939cf9dbeca2c4809b6442e0617",\n            "bd6163c57bfeccfacade73c93c4836d7b0cbcf30"\n          ],\n      '
    '    "tools/local_exact_review_fixture_scanner.py": [\n            "100644",\n            32,\n            "7'
    '12e8a1437d403817eac3c4cf1d23fb50adb504b1ae385844c261fc8c22f8741",\n            "9e2735d3917f5e06c1c325a24654'
    '99cc440dec63"\n          ],\n          "tools/local_exact_review_fixture_source_01.py": [\n            "1006'
    '44",\n            27,\n            "b23ddc0609d11809a59829cd4908dede4ac1f5617ed6107b42448343f3b4d2b9",\n    '
    '        "097c1d087e663a1d4fe3056f1abbd47691f62b15"\n          ]\n        },\n        "context_sha256": "0a9f'
    '68e6b23ab1fa717fdd1f3e804963d9066c24a54b01ed407d8af9882fd28b",\n        "end_column": 3,\n        "end_line"'
    ': 2,\n        "evidence": "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md#local-f76'
    '0ff0656892da0c469d0086902dd31c06684dde6f48d1b2e34b532a1f63f6e",\n        "historical_ledger_id": 102,\n     '
    '   "id": "f760ff0656892da0c469d0086902dd31c06684dde6f48d1b2e34b532a1f63f6e",\n        "path": "tools/local_e'
    'xact_review_fixture_source_01.py",\n        "reason": "NONSECURITY_GIT_NATIVE_ADDRESS",\n        "rule": "py'
    'thon.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",\n        "source_sha256": "b23ddc'
    '0609d11809a59829cd4908dede4ac1f5617ed6107b42448343f3b4d2b9",\n        "start_column": 1,\n        "start_lin'
    'e": 2\n      }\n    ],\n    "schema": "flitz.semgrep-local-exact-reviews/1",\n    "tool": "Semgrep OSS",\n  '
    '  "version": "1.185.0"\n  },\n  "records": {\n    "docs/security-reviews/semgrep-native-git-sha1-local-exact'
    '-2026-12-30.md": [\n      "100644",\n      "1bec9123f337283bd5a302524d4f9e1bfbae4297",\n      "232323204c6f6'
    "3616c206c6f6361746f72206632323664653061626662396437346238383265613539663035643334343130383538393631333962373"
    "36334336336396431646430653631313764616664340a496e76656e74656420657861637420736f7572636520726576696577206f6e6"
    "c792e0a232323204c6f63616c206c6f6361746f722066373630666630363536383932646130633436396430303836393032646433316"
    "3303636383464646536663438643162326533346235333261316636336636650a496e76656e74656420657861637420736f757263652"
    "0726576696577206f6e6c792e0a232323204c6f63616c206c6f6361746f7220323838353264616563373438303633653230636431393"
    "235653339643638363434346364373537393161376366306532663266343633623766313764356534300a496e76656e7465642065786"
    "1637420736f7572636520726576696577206f6e6c792e0a232323204c6f63616c206c6f6361746f72203233646461396363626361633"
    "96439323764306663643931356462656430303762616664316231336334373964613935303136343237306335336665653333380a496"
    "e76656e74656420657861637420736f7572636520726576696577206f6e6c792e0a232323204c6f63616c206c6f6361746f722038386"
    "336373565333231313263383265386166633034323963353064333635303439646364313465646163333036616138613061333139303"
    "9613739346134360a496e76656e74656420657861637420736f7572636520726576696577206f6e6c792e0a232323204c6f63616c206"
    "c6f6361746f7220356365346162623136346162633034386266633836633039616230636632383738353932636162666362636630613"
    "632366234346136373437336337363837380a496e76656e74656420657861637420736f7572636520726576696577206f6e6c792e0a2"
    "32323204c6f63616c206c6f6361746f72203166633663633432663737653638343234353265643862336264393463643539666532376"
    "63630393964646664623536393464653333633138373138613131370a496e76656e74656420657861637420736f75726365207265766"
    "96577206f6e6c792e0a232323204c6f63616c206c6f6361746f722066363639643432646465373738356437393765323738613538303"
    "1656139623733636666646530306635343234376539353162366638396166316130633366650a496e76656e746564206578616374207"
    "36f7572636520726576696577206f6e6c792e0a232323204c6f63616c206c6f6361746f7220393633396364393539633732663934626"
    "133383861333536643334386236373465623537626162343463666133393636383737326562626233353336643730650a496e76656e7"
    "4656420657861637420736f7572636520726576696577206f6e6c792e0a232323204c6f63616c206c6f6361746f72203033663536633"
    "434633430313963363265346635393766353232613834383832663635643563663737373430323863353364626437623432306562336"
    '33435350a496e76656e74656420657861637420736f7572636520726576696577206f6e6c792e0a"\n    ],\n    "tools/local_e'
    'xact_review_fixture_context.py": [\n      "100644",\n      "bd6163c57bfeccfacade73c93c4836d7b0cbcf30",\n    '
    '  "696e76656e7465642063616c6c657220666978747572650a"\n    ],\n    "tools/local_exact_review_fixture_scanner.'
    'py": [\n      "100644",\n      "9e2735d3917f5e06c1c325a2465499cc440dec63",\n      "696e76656e746564207363616'
    'e6e657220636f6e66696720666978747572650a"\n    ],\n    "tools/local_exact_review_fixture_source_00.py": [\n  '
    '    "100644",\n      "59377e9f2ee770f3880ea469b8eb1ade20c83465",\n      "696e76656e74656420736f7572636520666'
    '978747572652030300a"\n    ],\n    "tools/local_exact_review_fixture_source_01.py": [\n      "100644",\n     '
    ' "097c1d087e663a1d4fe3056f1abbd47691f62b15",\n      "696e76656e74656420736f7572636520666978747572652030310a"'
    '\n    ],\n    "tools/local_exact_review_fixture_source_02.py": [\n      "100644",\n      "03a2384a0d2fd6b278'
    '1b91d0a2d68761084406b6",\n      "696e76656e74656420736f7572636520666978747572652030320a"\n    ],\n    "tools'
    '/local_exact_review_fixture_source_03.py": [\n      "100644",\n      "dac2417f8b900f11fcce77a8acc0e08ae4b5c2'
    '95",\n      "696e76656e74656420736f7572636520666978747572652030330a"\n    ],\n    "tools/local_exact_review_'
    'fixture_source_04.py": [\n      "100644",\n      "fc290c459eb109aadfc1e98e7647d948570db2c1",\n      "696e766'
    '56e74656420736f7572636520666978747572652030340a"\n    ],\n    "tools/local_exact_review_fixture_source_05.py'
    '": [\n      "100644",\n      "6ad456bd038eb826cef8ca1f206659d5b0e3e240",\n      "696e76656e74656420736f75726'
    '36520666978747572652030350a"\n    ],\n    "tools/local_exact_review_fixture_source_06.py": [\n      "100644"'
    ',\n      "84ab6f8422463faf6f90cd54fa632c906207ef12",\n      "696e76656e74656420736f7572636520666978747572652'
    '030360a"\n    ],\n    "tools/local_exact_review_fixture_source_07.py": [\n      "100644",\n      "8d3e470d89'
    '0349f730a37d128eddcf0c5fe7229e",\n      "696e76656e74656420736f7572636520666978747572652030370a"\n    ],\n  '
    '  "tools/local_exact_review_fixture_source_08.py": [\n      "100644",\n      "73bc71d2e65f7cc9172d53bae07f25'
    'c2b7c34281",\n      "696e76656e74656420736f7572636520666978747572652030380a"\n    ],\n    "tools/local_exact'
    '_review_fixture_source_09.py": [\n      "100644",\n      "d2857d48ed83631773a2288ae4d3e3da7c2fb5bd",\n      '
    '"696e76656e74656420736f7572636520666978747572652030390a"\n    ]\n  },\n  "schema": "FLITZ_LOCAL_EXACT_REVIEW'
    '_INVENTED_PRE_SOURCE",\n  "scope": "Invented source bytes, synthetic Git metadata and fake historical number'
    's101-104 for isolated unit controls ONLY; no production alert or scanner approval."\n}\n'
)


# Separate invented active relation over the unchanged historical fixture above.
# These precomputed pins and numbers are synthetic only, never repository evidence.
INVENTED_TRANSITION = {
    "HISTORICAL_POLICY_BYTES": 16598,
    "HISTORICAL_POLICY_SHA256": "bd05281b05027d9d05446a4f6e9c81cc352cb118561ed86572006f6c047df326",
    "CURRENT_OBSERVATION": {
        "commit": "dddddddddddddddddddddddddddddddddddddddd",
        "run": 700001,
        "job": 700002,
        "count": 9,
        "locator_sha256": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "safe_log_sha256": "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
        "safe_log_extent": 1234,
        "scanner_result": "COMPLETE_RAW_LOCATORS",
        "prior_local_gate_result": "REFUSED",
    },
    "RETIRED_LOCAL_ID": "03f56c44c4019c62e4f597f522a84882f65d5cf7774028c53dbd7b420eb3c455",
    "RETIRED_KEY": (
        local.RULE,
        "tools/local_exact_review_fixture_source_09.py",
        10,
        1,
        10,
        3,
    ),
    "REPLACED_LOCAL_ID": "9639cd959c72f94ba388a356d348b674eb57bab44cfa39668772ebbb3536d70e",
    "REPLACED_KEY": (
        local.RULE,
        "tools/local_exact_review_fixture_source_08.py",
        9,
        1,
        9,
        3,
    ),
    "REPLACEMENT_SOURCE_SHA256": "abe8e894c8607bd62fece38e5238e95534192794e4c0b654eb5d5ca198d360a6",
    "REPLACEMENT_LOCAL_ID": "aff8cc34afc7d8e10c4d2ce2e4413e8f482a8d4c3053b5bf0cf509717160214a",
}
INVENTED_REPLACEMENT_SOURCE = b"invented source fixture 08 strong-only current\n"
INVENTED_REPLACEMENT_NATIVE = "caacb0711d1ff9f5647078c121d4593c6f16e8be"
INVENTED_EVIDENCE_NATIVE = "ee7d00cdb636068d579f8aee33c7e60333caa19a"
INVENTED_DUPLICATE_EVIDENCE_NATIVE = "ed5aff8fa0638c7ecc8f53b40badf3c97a0b1164"


def raw_policy(p):
    return local.canonical(p) + b"\n"


class LocalExactReviewTests(unittest.TestCase):
    def setUp(self):
        self.data = json.loads(FIXTURE)
        obs = tuple((*r[:-1], tuple(r[-1])) for r in self.data["observed"])
        self.addCleanup(patch.stopall)
        patch.object(local, "OBSERVED", obs).start()
        patch.multiple(local, **INVENTED_TRANSITION).start()
        # Explicit historical-v2 fixture route only. No live v2 fallback exists.
        self.live_policy_reader = local.read_local_policy
        self.live_active_rows = local.active_rows
        self.live_retired_keys = local.forward_retired_keys
        patch.object(local, "read_local_policy", local.read_prior_policy).start()
        patch.object(local, "active_rows", local.prior_active_rows).start()
        patch.object(local, "forward_retired_keys", set).start()
        self.historical_policy = self.data["policy"]
        self.historical_keys = [tuple(k) for k in self.data["keys"]]
        self.historic = self.data["historic"]
        self.records = copy.deepcopy(self.data["records"])
        self.keys = [k for k in self.historical_keys if k != local.RETIRED_KEY]
        self.records[local.REPLACED_KEY[1]] = [
            "100644",
            INVENTED_REPLACEMENT_NATIVE,
            INVENTED_REPLACEMENT_SOURCE.hex(),
        ]
        evidence = bytes.fromhex(self.records[local.EVIDENCE][2])
        evidence += b"\n### Local locator " + local.REPLACEMENT_LOCAL_ID.encode("ascii") + b"\n"
        self.records[local.EVIDENCE] = ["100644", INVENTED_EVIDENCE_NATIVE, evidence.hex()]
        rows = []
        for existing in self.historical_policy["rows"]:
            if existing["id"] == local.RETIRED_LOCAL_ID:
                continue
            row = copy.deepcopy(existing)
            if row["id"] == local.REPLACED_LOCAL_ID:
                row["id"] = local.REPLACEMENT_LOCAL_ID
                row["source_sha256"] = local.REPLACEMENT_SOURCE_SHA256
                row["evidence"] = local.EVIDENCE + "#local-" + local.REPLACEMENT_LOCAL_ID
            pins = {}
            for name in row["context_paths"]:
                mode, native, raw = self.record(name)
                pins[name] = [mode, len(raw), local.strong(raw), native]
            row["context_pins"] = pins
            row["context_sha256"] = local.strong(local.canonical(pins))
            rows.append(row)
        self.policy = {
            **self.historical_policy,
            "schema": local.PRIOR_SCHEMA,
            "historical_rows": self.historical_policy["rows"],
            "current_observation": local.CURRENT_OBSERVATION,
            "retired_local_ids": [local.RETIRED_LOCAL_ID],
            "replaced_local_id": {"old": local.REPLACED_LOCAL_ID, "new": local.REPLACEMENT_LOCAL_ID},
            "rows": sorted(rows, key=lambda row: row["id"]),
        }

    def record(self, name, records=None):
        mode, native, raw = (self.records if records is None else records)[name]
        return mode, native, bytes.fromhex(raw)

    def checkout(self, name, records=None):
        return local.strong(self.record(name, records)[2].replace(b"\r\n", b"\n"))

    def match(self, policy=None, keys=None, historic=None, records=None, checkout=None):
        rows = local.read_local_policy(raw_policy(self.policy if policy is None else policy))
        return local.compare_local_scope(
            rows,
            self.keys if keys is None else keys,
            self.historic if historic is None else historic,
            lambda n: self.record(n, records),
            self.checkout
            if checkout is None and records is None
            else (checkout if checkout is not None else lambda n: self.checkout(n, records)),
            self.data["current_commit"],
        )

    def test_exact_local_full_and_unrelated(self):
        self.assertNotEqual(self.data["current_commit"], local.OBSERVED_COMMIT)
        result = self.match()
        self.assertEqual(len(result), 9)
        self.assertEqual(set(result.values()), {r["id"] for r in self.policy["rows"]})
        self.assertEqual(self.match(keys=[]), {})
        self.assertEqual(
            len(local.read_historical_policy(raw_policy(self.historical_policy))),
            10,
        )
        with self.assertRaises(ValueError):
            local.read_local_policy(raw_policy(self.historical_policy))
        self.assertEqual(self.match(keys=[("invented-new-rule", "tools/unreviewed.py", 1, 1, 1, 2)]), {})

    def policy_refusal_variants(self, policy):
        def changed(fn):
            p = copy.deepcopy(policy)
            fn(p)
            return raw_policy(p)

        variants = {
            "schema": changed(lambda p: p.__setitem__("schema", "wrong")),
            "duplicate-json": raw_policy(policy).replace(b'{"category":', b'{"schema":"forged","category":', 1),
            "missing-local": changed(lambda p: p["rows"].pop()),
            "extra-local": changed(lambda p: p["rows"].append(copy.deepcopy(p["rows"][0]))),
            "duplicate-id": changed(lambda p: p["rows"][1].__setitem__("id", p["rows"][0]["id"])),
            "duplicate-locator": changed(
                lambda p: p["rows"][1].update(
                    {
                        k: p["rows"][0][k]
                        for k in (
                            "rule",
                            "path",
                            "start_line",
                            "start_column",
                            "end_line",
                            "end_column",
                            "source_sha256",
                        )
                    }
                )
            ),
            "forged-id": changed(lambda p: p["rows"][0].__setitem__("id", "0" * 64)),
            "unsupported-historical": changed(
                lambda p: next(r for r in p["rows"] if r["historical_ledger_id"] is not None).__setitem__(
                    "historical_ledger_id", 999
                )
            ),
            "invented-id-for-null": changed(
                lambda p: next(r for r in p["rows"] if r["historical_ledger_id"] is None).__setitem__(
                    "historical_ledger_id", 999
                )
            ),
            "version-drift": changed(lambda p: p.__setitem__("version", "1.190.0")),
            "range-drift": changed(lambda p: p["rows"][0].__setitem__("start_line", 999)),
            "source-sha-drift": changed(lambda p: p["rows"][0].__setitem__("source_sha256", "0" * 64)),
            "missing-context": changed(lambda p: p["rows"][0]["context_paths"].pop()),
            "unsafe-context": changed(lambda p: p["rows"][0]["context_paths"].append("../fixture")),
            "duplicate-context": changed(
                lambda p: p["rows"][0]["context_paths"].append(p["rows"][0]["context_paths"][0])
            ),
            "extra-fields": changed(lambda p: p["rows"][0].__setitem__("message", "invented")),
            "fake-dashboard-id": changed(lambda p: p["rows"][0].__setitem__("github_alert_id", 999)),
            "bool-coordinate": changed(lambda p: p["rows"][0].__setitem__("start_column", True)),
            "bool-historical": changed(
                lambda p: next(r for r in p["rows"] if r["historical_ledger_id"] is not None).__setitem__(
                    "historical_ledger_id", True
                )
            ),
        }
        return variants

    def test_policy_exact_refusals(self):
        for label, raw in self.policy_refusal_variants(self.policy).items():
            with self.subTest(case=label), self.assertRaises(ValueError):
                local.read_local_policy(raw)
        for label, raw in self.policy_refusal_variants(self.historical_policy).items():
            with self.subTest(case="historical-" + label), self.assertRaises(ValueError):
                local.read_historical_policy(raw)

    def test_historical_policy_integrity_and_exact_transition(self):
        old = local.read_historical_policy(raw_policy(self.historical_policy))
        current = local.read_local_policy(raw_policy(self.policy))
        self.assertEqual({row["id"] for row in old}, {row["id"] for row in self.policy["historical_rows"]})
        self.assertEqual(len(old), 10)
        self.assertEqual(len(current), 9)
        self.assertEqual(sum(row["historical_ledger_id"] is not None for row in current), 4)
        self.assertEqual(self.match()[local.REPLACED_KEY], local.REPLACEMENT_LOCAL_ID)
        self.assertNotIn(local.RETIRED_LOCAL_ID, self.match().values())
        self.assertNotIn(local.REPLACED_LOCAL_ID, self.match().values())

        def changed(fn):
            policy = copy.deepcopy(self.policy)
            fn(policy)
            return raw_policy(policy)

        variants = {
            "missing-historic-retired": changed(
                lambda p: p["historical_rows"].remove(
                    next(row for row in p["historical_rows"] if row["id"] == local.RETIRED_LOCAL_ID)
                )
            ),
            "mutated-historical-source": changed(lambda p: p["historical_rows"][0].update(source_sha256="0" * 64)),
            "changed-historical-pin": changed(
                lambda p: p["historical_rows"][0]["context_pins"][local.EVIDENCE].__setitem__(1, 1)
            ),
            "history-count-nine": changed(lambda p: p["observed"].update(count=9)),
            "retired-id-drift": changed(lambda p: p.update(retired_local_ids=["0" * 64])),
            "replacement-id-drift": changed(lambda p: p["replaced_local_id"].update(new=local.REPLACED_LOCAL_ID)),
            "missing-actual-observation": changed(lambda p: p.pop("current_observation")),
            "extra-actual-observation-field": changed(lambda p: p["current_observation"].update(extra=True)),
        }
        for field in ("commit", "run", "job", "count", "locator_sha256", "safe_log_sha256", "safe_log_extent"):
            variants["current-" + field] = changed(
                lambda p, selected=field: p["current_observation"].__setitem__(selected, True)
            )
        # Even a new internally consistent context hash cannot rewrite the original history pin.
        altered = copy.deepcopy(self.policy)
        row = altered["historical_rows"][0]
        row["context_pins"][local.EVIDENCE][2] = "0" * 64
        row["context_sha256"] = local.strong(local.canonical(row["context_pins"]))
        variants["rehashed-historical-context"] = raw_policy(altered)
        old_id = copy.deepcopy(self.policy)
        row = next(row for row in old_id["rows"] if row["id"] == local.REPLACEMENT_LOCAL_ID)
        row["id"] = local.REPLACED_LOCAL_ID
        row["evidence"] = local.EVIDENCE + "#local-" + local.REPLACED_LOCAL_ID
        old_id["rows"].sort(key=lambda row: row["id"])
        variants["active-old-replaced-id-reuse"] = raw_policy(old_id)
        for label, raw in variants.items():
            with self.subTest(case=label), self.assertRaises(ValueError):
                local.read_local_policy(raw)

    def test_retired_locator_reappearance_and_current_nine_only(self):
        for keys in (
            self.historical_keys,
            [local.RETIRED_KEY],
            self.keys[:-1],
            self.keys + [self.keys[0]],
            self.keys + [("invented-new-rule", "tools/unreviewed.py", 1, 1, 1, 2)],
        ):
            with self.subTest(keys=keys), self.assertRaises(ValueError):
                self.match(keys=keys)
        for keys in (self.historical_keys, [local.RETIRED_KEY], self.keys[:-1]):
            report, sarif = self.joined_reports(keys)
            receipt = []
            with self.subTest(joined=keys), self.assertRaises(ValueError):
                self.gate_fake(report, sarif, 1, receipt)
            self.assertEqual(receipt, [])

    def test_current_context_refusals(self):
        source = self.keys[0][1]
        caller = "tools/local_exact_review_fixture_context.py"
        scanner = "tools/local_exact_review_fixture_scanner.py"

        def drift(name, slot, value):
            r = copy.deepcopy(self.records)
            r[name][slot] = value
            return r

        for label, records in {
            "raw-body": drift(source, 2, b"different source\n".hex()),
            "native": drift(source, 1, "0" * 40),
            "mode": drift(source, 0, "120000"),
            "caller": drift(caller, 2, b"different caller\n".hex()),
            "scanner": drift(scanner, 2, b"different scanner\n".hex()),
            "evidence": drift(local.EVIDENCE, 2, b"missing headings\n".hex()),
        }.items():
            with self.subTest(case=label), self.assertRaises(ValueError):
                self.match(records=records)
        with self.assertRaises(ValueError):
            self.match(checkout=lambda name: "0" * 64)
        with self.assertRaises(ValueError):
            self.match(keys=self.keys[:-1])
        with self.assertRaises(ValueError):
            self.match(keys=self.keys + [self.keys[0]])
        historic = copy.deepcopy(self.historic)
        historic[0]["alert"] = "999"
        with self.assertRaises(ValueError):
            self.match(historic=historic)
        with patch.object(local, "MAX_CONTEXT", 1), self.assertRaises(ValueError):
            self.match()
        # Even if the evidence body pin is rewritten to a new valid hash,
        # missing distinct review headings must still refuse.
        records = drift(local.EVIDENCE, 2, b"missing headings\n".hex())
        p = copy.deepcopy(self.policy)
        raw = self.record(local.EVIDENCE, records)[2]
        for row in p["rows"]:
            row["context_pins"][local.EVIDENCE][1] = len(raw)
            row["context_pins"][local.EVIDENCE][2] = local.strong(raw)
            row["context_sha256"] = local.strong(local.canonical(row["context_pins"]))
        with self.assertRaises(ValueError):
            self.match(policy=p, records=records)

        # Rebind exact synthetic native metadata and all active evidence pins.
        # The policy grammar accepts; the duplicate current heading still refuses.
        duplicate = self.record(local.EVIDENCE)[2]
        duplicate += b"\n### Local locator " + local.REPLACEMENT_LOCAL_ID.encode("ascii") + b"\n"
        records = drift(local.EVIDENCE, 2, duplicate.hex())
        records[local.EVIDENCE][1] = INVENTED_DUPLICATE_EVIDENCE_NATIVE
        p = copy.deepcopy(self.policy)
        mode, native, raw = self.record(local.EVIDENCE, records)
        for row in p["rows"]:
            row["context_pins"][local.EVIDENCE] = [mode, len(raw), local.strong(raw), native]
            row["context_sha256"] = local.strong(local.canonical(row["context_pins"]))
        self.assertEqual(local.read_local_policy(raw_policy(p)), p["rows"])
        with self.assertRaises(ValueError):
            self.match(policy=p, records=records)

    def joined_reports(self, keys=None, version=local.VERSION):
        selected = self.keys if keys is None else keys
        results = [
            {"check_id": rule, "path": path, "start": {"line": sl, "col": sc}, "end": {"line": el, "col": ec}}
            for rule, path, sl, sc, el, ec in selected
        ]
        sarif = [
            {
                "ruleId": rule,
                "locations": [
                    {
                        "physicalLocation": {
                            "artifactLocation": {"uri": path, "uriBaseId": "%SRCROOT%"},
                            "region": {"startLine": sl, "startColumn": sc, "endLine": el, "endColumn": ec},
                        }
                    }
                ],
            }
            for rule, path, sl, sc, el, ec in selected
        ]
        return {"version": version, "results": results}, {
            "version": "2.1.0",
            "runs": [{"tool": {"driver": {"name": local.TOOL, "semanticVersion": version}}, "results": sarif}],
        }

    def gate_fake(self, report, sarif, scanner_exit, receipt, checkout=None):
        old = b"invented prior ledger raw\n"
        policy = raw_policy(self.policy)

        def blob(root, commit, name):
            self.assertEqual(commit, self.data["current_commit"])
            if name == gate.CURRENT_POLICY:
                return old
            if name == local.POLICY_PATH:
                return policy
            return self.record(name)[2]

        def digest(root, name):
            return (
                local.strong(blob(root, self.data["current_commit"], name).replace(b"\r\n", b"\n"))
                if checkout is None
                else checkout(name)
            )

        def git_call(argv, **options):
            self.assertEqual(argv[0], "git")
            if argv[1:] == ["rev-parse", "--verify", "HEAD"]:
                return SimpleNamespace(stdout=(self.data["current_commit"] + "\n").encode())
            self.assertEqual(argv[1:4], ["ls-tree", "-l", "-z"])
            self.assertEqual(argv[4:6], [self.data["current_commit"], "--"])
            mode, native, raw = self.record(argv[6])
            return SimpleNamespace(stdout=f"{mode} blob {native} {len(raw)}\t{argv[6]}\0".encode())

        with (
            patch.object(gate, "committed_review_blob", blob),
            patch.object(gate, "source_digest", digest),
            patch.object(gate, "read_current_reviews", lambda _: self.historic),
            patch.object(gate, "executable_path", lambda _: "git"),
            patch.object(gate.subprocess, "run", git_call),
        ):
            return gate.admit_scan(
                Path("/invented"),
                self.data["current_commit"],
                local.REPOSITORY,
                report,
                sarif,
                scanner_exit,
                local_review_receipt=receipt,
            )

    def test_joined_actual_route_and_new_unmatched_refusal(self):
        report, sarif = self.joined_reports()
        receipt = []
        self.assertEqual(self.gate_fake(report, sarif, 1, receipt), [])
        self.assertEqual(receipt, sorted(r["id"] for r in self.policy["rows"]))
        keys = self.keys + [("invented-new-rule", "tools/unreviewed.py", 1, 1, 1, 2)]
        report, sarif = self.joined_reports(keys)
        receipt = []
        with self.assertRaises(ValueError):
            self.gate_fake(report, sarif, 1, receipt)
        self.assertEqual(receipt, [])
        report, sarif = self.joined_reports()
        broken = copy.deepcopy(sarif)
        broken["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["region"]["startColumn"] = 2
        for a, b, c in ((report, broken, 1), (report, sarif, 0), self.joined_reports(version="1.190.0") + (1,)):
            receipt = []
            with self.assertRaises(ValueError):
                self.gate_fake(a, b, c, receipt)
            self.assertEqual(receipt, [])

    def test_forward_exact_four_and_live_v2_refusal(self):
        prior = copy.deepcopy(self.policy)
        old_keys = list(self.keys)
        evidence = self.record(local.EVIDENCE)[2]
        # Fixed invented framed Git object addresses, not security hashes.
        fixtures = (
            (0, 0, "e98a528f97a98caafe6de4d9ea4cf65c261c584b"),
            (1, 0, "bfec2b6bc92103802624c24394d961f15e4b8bb1"),
            (4, 0, "4226fc1fb892c335f55676cc6875dce8f1467511"),
            (5, 20, "d66f84529bd944e64e74b1584e973e81d935ced4"),
        )
        replacements = []
        current = copy.deepcopy(prior["rows"])
        for index, shift, native in fixtures:
            path = f"tools/local_exact_review_fixture_source_{index:02d}.py"
            row = next(r for r in current if r["path"] == path)
            before = local.key_of(row)
            old_id = row["id"]
            raw = f"invented forward source {index:02d}\n".encode("ascii")
            self.records[path] = ["100644", native, raw.hex()]
            row["source_sha256"] = local.strong(raw)
            row["start_line"] += shift
            row["end_line"] += shift
            key = local.key_of(row)
            row["id"] = local.local_id(key, row["source_sha256"])
            row["evidence"] = local.EVIDENCE + "#local-" + row["id"]
            replacements.append((old_id, row["id"], *key[2:], row["source_sha256"]))
            if key != before:
                self.keys[self.keys.index(before)] = key
            evidence += b"\n### Local locator " + row["id"].encode("ascii") + b"\n"
        self.records[local.EVIDENCE] = ["100644", "0d1791089e2e70e421d994a12b459d57d150bedb", evidence.hex()]
        for row in current:
            pins = {}
            for name in row["context_paths"]:
                mode, native, raw = self.record(name)
                pins[name] = [mode, len(raw), local.strong(raw), native]
            row["context_pins"] = pins
            row["context_sha256"] = local.strong(local.canonical(pins))
        replacements.sort()
        observation = {
            "commit": "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee",
            "run": 800001,
            "job": 800002,
            "count": 9,
            "locator_bytes": 1111,
            "locator_sha256": "c" * 64,
            "scanner_result": "COMPLETE_RAW_LOCATORS",
            "prior_local_gate_result": "REFUSED",
            "coverage_result": "SUCCESS",
            "sarif_result": "SUCCESS",
        }
        self.policy = {
            **prior,
            "schema": local.SCHEMA,
            "prior_rows": prior["rows"],
            "forward_observation": observation,
            "forward_replacements": [{"old": r[0], "new": r[1]} for r in replacements],
            "rows": sorted(current, key=lambda row: row["id"]),
        }
        with patch.multiple(
            local,
            read_local_policy=self.live_policy_reader,
            active_rows=self.live_active_rows,
            forward_retired_keys=self.live_retired_keys,
            PRIOR_POLICY_BYTES=len(raw_policy(prior)),
            PRIOR_POLICY_SHA256=local.strong(raw_policy(prior)),
            FORWARD_OBSERVATION=observation,
            FORWARD_REPLACEMENTS=tuple(replacements),
        ):
            rows = local.read_local_policy(raw_policy(self.policy))
            self.assertEqual(len(rows), 9)
            self.assertEqual(set(self.match().values()), {r["id"] for r in rows})
            self.assertTrue({r[0] for r in replacements}.isdisjoint(self.match().values()))
            report, sarif = self.joined_reports()
            receipt = []
            self.assertEqual(self.gate_fake(report, sarif, 1, receipt), [])
            self.assertEqual(receipt, sorted(r["id"] for r in rows))
            with self.assertRaises(ValueError):
                local.read_local_policy(raw_policy(prior))
            for keys in (old_keys, list(set(old_keys) - set(self.keys)), self.keys[:-1], self.keys + [old_keys[5]]):
                with self.subTest(keys=keys), self.assertRaises(ValueError):
                    self.match(keys=keys)
            variants = (
                lambda p: p["forward_observation"].update(run=True),
                lambda p: p["forward_observation"].update(locator_sha256="0" * 64),
                lambda p: p["forward_replacements"].pop(),
                lambda p: p["forward_replacements"][0].update(new="0" * 64),
                lambda p: p["prior_rows"][0].update(source_sha256="0" * 64),
                lambda p: p["current_observation"].update(count=8),
                lambda p: p["historical_rows"][0].update(source_sha256="0" * 64),
                lambda p: p["rows"].pop(),
                lambda p: p["rows"][0].update(id="0" * 64),
            )
            for index, mutate in enumerate(variants):
                altered = copy.deepcopy(self.policy)
                mutate(altered)
                with self.subTest(variant=index), self.assertRaises(ValueError):
                    local.read_local_policy(raw_policy(altered))
            altered = copy.deepcopy(self.policy)
            row = altered["prior_rows"][0]
            row["context_pins"][local.EVIDENCE][2] = "0" * 64
            row["context_sha256"] = local.strong(local.canonical(row["context_pins"]))
            with self.assertRaises(ValueError):
                local.read_local_policy(raw_policy(altered))
            old_records = copy.deepcopy(self.records)
            old_records["tools/local_exact_review_fixture_source_00.py"] = self.data["records"][
                "tools/local_exact_review_fixture_source_00.py"
            ]
            with self.assertRaises(ValueError):
                self.match(records=old_records)
