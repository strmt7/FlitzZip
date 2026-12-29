"""Original bounded clean-shipping evidence relations, not release authority.

No I/O, build, packaging, scanner, entitlement, supplier or legal approval.
Exact product-specific development graphs only; each successful relation
remains HOLD for commercial distribution and Store release.
"""

from __future__ import annotations

import hashlib
import json
import re

SKELETON = json.loads(r"""{
  "strmt7/FlitzZip": {
    "roles": {
      ".gitattributes": "governance",
      "LICENSE": "governance",
      "LICENSES/AGPL-3.0-historical-root.txt": "legacy_governance",
      "LICENSES/AGPL-3.0.txt": "legacy_governance",
      "LICENSES/Flitz-Noncommercial-1.0.txt": "governance",
      "LICENSING.md": "governance",
      "clean_product/CMakeLists.txt": "build",
      "clean_product/flzip_raw_core.cpp": "tu",
      "clean_product/flzip_raw_core.hpp": "header",
      "clean_product/flzip_raw_extract.cpp": "tu",
      "clean_product/flzip_raw_extract.hpp": "header",
      "clean_product/flzip_raw_extract_controller.hpp": "header",
      "clean_product/flzip_raw_multi.cpp": "tu",
      "clean_product/flzip_raw_multi.hpp": "header",
      "clean_product_create/CMakeLists.txt": "build",
      "clean_product_create/flzip_raw_create.cpp": "tu",
      "clean_product_create/flzip_raw_create.hpp": "header",
      "clean_product_create/flzip_raw_create_controller.hpp": "header",
      "docs/third-party.md": "governance",
      "resources/licenses/license-notices.json": "legacy_governance",
      "resources/licenses/store-candidate-license-notices.json": "legacy_governance",
      "resources/store/original-store-candidate-payload-plan.json": "legacy_governance",
      "resources/store/original-store-classic-candidate-payload-plan.json": "legacy_governance",
      "tools/ci/flitz_license_provenance.py": "development_tool"
    },
    "targets": [
      {
        "cmake": "clean_product_create/CMakeLists.txt",
        "defines": [],
        "id": "flitzzip_clean_create_controller",
        "kind": "static",
        "links": [
          "flitzzip_clean_create_raw_multi"
        ],
        "options": [],
        "source_deps": [
          "clean_product/flzip_raw_multi.hpp",
          "clean_product_create/flzip_raw_create.cpp",
          "clean_product_create/flzip_raw_create.hpp",
          "clean_product_create/flzip_raw_create_controller.hpp"
        ],
        "system_links": [],
        "tu": "clean_product_create/flzip_raw_create.cpp"
      },
      {
        "cmake": "clean_product_create/CMakeLists.txt",
        "defines": [],
        "id": "flitzzip_clean_create_raw_multi",
        "kind": "static",
        "links": [],
        "options": [],
        "source_deps": [
          "clean_product/flzip_raw_multi.cpp",
          "clean_product/flzip_raw_multi.hpp"
        ],
        "system_links": [],
        "tu": "clean_product/flzip_raw_multi.cpp"
      },
      {
        "cmake": "clean_product/CMakeLists.txt",
        "defines": [],
        "id": "flitzzip_clean_raw_v1",
        "kind": "static",
        "links": [],
        "options": [],
        "source_deps": [
          "clean_product/flzip_raw_core.cpp",
          "clean_product/flzip_raw_core.hpp"
        ],
        "system_links": [],
        "tu": "clean_product/flzip_raw_core.cpp"
      },
      {
        "cmake": "clean_product/CMakeLists.txt",
        "defines": [],
        "id": "flitzzip_clean_raw_v1_extract",
        "kind": "static",
        "links": [
          "flitzzip_clean_raw_v1_multi"
        ],
        "options": [],
        "source_deps": [
          "clean_product/flzip_raw_extract.cpp",
          "clean_product/flzip_raw_extract.hpp",
          "clean_product/flzip_raw_extract_controller.hpp",
          "clean_product/flzip_raw_multi.hpp"
        ],
        "system_links": [],
        "tu": "clean_product/flzip_raw_extract.cpp"
      },
      {
        "cmake": "clean_product/CMakeLists.txt",
        "defines": [],
        "id": "flitzzip_clean_raw_v1_multi",
        "kind": "static",
        "links": [],
        "options": [],
        "source_deps": [
          "clean_product/flzip_raw_multi.cpp",
          "clean_product/flzip_raw_multi.hpp"
        ],
        "system_links": [],
        "tu": "clean_product/flzip_raw_multi.cpp"
      }
    ],
    "includes": {
      "clean_product/flzip_raw_core.cpp": {
        "angles": [
          "algorithm",
          "functional",
          "new",
          "string_view",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product/flzip_raw_core.hpp",
            "spelling": "flzip_raw_core.hpp"
          }
        ]
      },
      "clean_product/flzip_raw_core.hpp": {
        "angles": [
          "cstddef",
          "cstdint",
          "span",
          "vector"
        ],
        "quotes": []
      },
      "clean_product/flzip_raw_extract.cpp": {
        "angles": [],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product/flzip_raw_extract_controller.hpp",
            "spelling": "flzip_raw_extract_controller.hpp"
          }
        ]
      },
      "clean_product/flzip_raw_extract.hpp": {
        "angles": [
          "array",
          "cstddef",
          "cstdint",
          "span",
          "string_view"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product/flzip_raw_multi.hpp",
            "spelling": "flzip_raw_multi.hpp"
          }
        ]
      },
      "clean_product/flzip_raw_extract_controller.hpp": {
        "angles": [
          "algorithm",
          "type_traits",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product/flzip_raw_extract.hpp",
            "spelling": "flzip_raw_extract.hpp"
          }
        ]
      },
      "clean_product/flzip_raw_multi.cpp": {
        "angles": [
          "algorithm",
          "functional",
          "new",
          "stdexcept",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product/flzip_raw_multi.hpp",
            "spelling": "flzip_raw_multi.hpp"
          }
        ]
      },
      "clean_product/flzip_raw_multi.hpp": {
        "angles": [
          "array",
          "cstddef",
          "cstdint",
          "span",
          "string_view",
          "vector"
        ],
        "quotes": []
      },
      "clean_product_create/flzip_raw_create.cpp": {
        "angles": [],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product_create/flzip_raw_create_controller.hpp",
            "spelling": "flzip_raw_create_controller.hpp"
          }
        ]
      },
      "clean_product_create/flzip_raw_create.hpp": {
        "angles": [
          "array",
          "cstddef",
          "cstdint",
          "span",
          "string_view",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product/flzip_raw_multi.hpp",
            "spelling": "flzip_raw_multi.hpp"
          }
        ]
      },
      "clean_product_create/flzip_raw_create_controller.hpp": {
        "angles": [
          "algorithm",
          "type_traits",
          "new",
          "stdexcept",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "clean_product_create/flzip_raw_create.hpp",
            "spelling": "flzip_raw_create.hpp"
          }
        ]
      }
    }
  },
  "strmt7/FlitzFS": {
    "roles": {
      ".gitattributes": "governance",
      "LICENSE": "governance",
      "LICENSES/AGPL-3.0.txt": "legacy_governance",
      "LICENSES/Flitz-Noncommercial-1.0.txt": "governance",
      "LICENSING.md": "governance",
      "clean_product/CMakeLists.txt": "build",
      "clean_product/windows_file_cli.cpp": "tu",
      "docs/DEPENDENCY_AUDIT.md": "governance",
      "src/clean_file_core.cpp": "tu",
      "src/clean_file_core.hpp": "header",
      "src/clean_generation.hpp": "header",
      "src/clean_generation_recovery.hpp": "header",
      "src/framed_prefix_block_research.hpp": "header",
      "tools/ci/flitz_license_provenance.py": "development_tool"
    },
    "targets": [
      {
        "cmake": "clean_product/CMakeLists.txt",
        "defines": [],
        "id": "flitzfs_clean_core",
        "kind": "static",
        "links": [],
        "options": [],
        "source_deps": [
          "src/clean_file_core.cpp",
          "src/clean_file_core.hpp",
          "src/clean_generation.hpp",
          "src/framed_prefix_block_research.hpp"
        ],
        "system_links": [],
        "tu": "src/clean_file_core.cpp"
      },
      {
        "cmake": "clean_product/CMakeLists.txt",
        "defines": [
          "UNICODE",
          "_UNICODE",
          "WINVER=0x0A00",
          "_WIN32_WINNT=0x0A00",
          "NTDDI_VERSION=NTDDI_WIN11_GE"
        ],
        "id": "flitzfs_clean_windows_cli",
        "kind": "development_exe",
        "links": [
          "flitzfs_clean_core"
        ],
        "options": [
          "FLITZ_FS_ENABLE_CLEAN_WIN32_CLI=ON"
        ],
        "source_deps": [
          "clean_product/windows_file_cli.cpp",
          "src/clean_file_core.hpp",
          "src/clean_generation.hpp",
          "src/clean_generation_recovery.hpp",
          "src/framed_prefix_block_research.hpp"
        ],
        "system_links": [
          "Advapi32",
          "Kernel32"
        ],
        "tu": "clean_product/windows_file_cli.cpp"
      }
    ],
    "includes": {
      "clean_product/windows_file_cli.cpp": {
        "angles": [
          "windows.h",
          "aclapi.h",
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "cstdio",
          "cstring",
          "iterator",
          "limits",
          "stdexcept",
          "string",
          "string_view",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "src/clean_file_core.hpp",
            "spelling": "clean_file_core.hpp"
          },
          {
            "inactive": null,
            "resolved": "src/clean_generation_recovery.hpp",
            "spelling": "clean_generation_recovery.hpp"
          }
        ]
      },
      "src/clean_file_core.cpp": {
        "angles": [],
        "quotes": [
          {
            "inactive": null,
            "resolved": "src/clean_file_core.hpp",
            "spelling": "clean_file_core.hpp"
          }
        ]
      },
      "src/clean_file_core.hpp": {
        "angles": [
          "cstddef",
          "cstdint"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "src/clean_generation.hpp",
            "spelling": "clean_generation.hpp"
          }
        ]
      },
      "src/clean_generation.hpp": {
        "angles": [
          "algorithm",
          "array",
          "bit",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "stdexcept",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "src/framed_prefix_block_research.hpp",
            "spelling": "framed_prefix_block_research.hpp"
          }
        ]
      },
      "src/clean_generation_recovery.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "optional",
          "stdexcept"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "src/clean_generation.hpp",
            "spelling": "clean_generation.hpp"
          }
        ]
      },
      "src/framed_prefix_block_research.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "stdexcept",
          "utility",
          "vector"
        ],
        "quotes": []
      }
    }
  },
  "strmt7/FlitzRAM": {
    "roles": {
      ".gitattributes": "governance",
      "LICENSE": "governance",
      "LICENSES/AGPL-3.0.txt": "legacy_governance",
      "LICENSES/Flitz-Noncommercial-1.0.txt": "governance",
      "LICENSING.md": "governance",
      "RELEASE-DEPENDENCIES.md": "governance",
      "research/common_cpu_block/CMakeLists.txt": "build",
      "research/common_cpu_block/block_codec_v1.cpp": "tu",
      "research/common_cpu_block/block_codec_v1.hpp": "header",
      "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": "header",
      "research/common_cpu_block/block_codec_v1_wire.hpp": "header",
      "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": "header",
      "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": "header",
      "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": "header",
      "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": "header",
      "research/decimal_lane/context_rank/context_rank_frame.hpp": "header",
      "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": "header",
      "research/decimal_lane/context_rank/context_rank_oracle.hpp": "header",
      "research/decimal_lane/context_rank/context_rank_reference.hpp": "header",
      "research/decimal_lane/context_rank/cr_jl_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_jl_reference.hpp": "header",
      "research/decimal_lane/context_rank/cr_jl_types.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": "header",
      "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_jt_oracle.hpp": "header",
      "research/decimal_lane/context_rank/cr_jt_reference.hpp": "header",
      "research/decimal_lane/context_rank/cr_jt_types.hpp": "header",
      "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": "header",
      "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": "header",
      "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": "header",
      "tools/ci/flitz_license_provenance.py": "development_tool"
    },
    "targets": [
      {
        "cmake": "research/common_cpu_block/CMakeLists.txt",
        "defines": [
          "FLITZ_RAM_CLEAN_PHRASE_PROFILE=1"
        ],
        "id": "flitz_ram_common_cpu_block_v1",
        "kind": "research_static",
        "links": [],
        "options": [
          "FLITZ_RAM_ENABLE_COMMON_CPU_BLOCK_CODEC_V1_DEV=ON"
        ],
        "source_deps": [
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
          "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp"
        ],
        "system_links": [],
        "tu": "research/common_cpu_block/block_codec_v1.cpp"
      }
    ],
    "includes": {
      "research/common_cpu_block/block_codec_v1.cpp": {
        "angles": [
          "algorithm",
          "atomic",
          "cstddef",
          "cstdint",
          "new",
          "optional",
          "utility",
          "variant",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/common_cpu_block/block_codec_v1_wire.hpp",
            "spelling": "block_codec_v1_wire.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
            "spelling": "block_codec_v1_fast_nomatch.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
            "spelling": "cr_joint_schedule_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
            "spelling": "cr_joint_schedule_frame_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
            "spelling": "cr_joint_literal_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
            "spelling": "cr_joint_literal_frame_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
            "spelling": "cr_joint_tail_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
            "spelling": "cr_joint_tail_frame_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
            "spelling": "cr_joint_residual_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp",
            "spelling": "cr_joint_residual_frame_oracle.hpp"
          }
        ]
      },
      "research/common_cpu_block/block_codec_v1.hpp": {
        "angles": [
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "span"
        ],
        "quotes": []
      },
      "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": {
        "angles": [],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/common_cpu_block/block_codec_v1.hpp",
            "spelling": "block_codec_v1.hpp"
          }
        ]
      },
      "research/common_cpu_block/block_codec_v1_wire.hpp": {
        "angles": [
          "algorithm",
          "array",
          "functional",
          "memory",
          "optional"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/common_cpu_block/block_codec_v1.hpp",
            "spelling": "block_codec_v1.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
            "spelling": "owned_v2_sha256.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
            "spelling": "owned_wire_primitives.hpp"
          }
        ]
      },
      "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
            "spelling": "adaptive_context_reference.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
            "spelling": "phrase_dependency_profile.hpp"
          }
        ]
      },
      "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "memory",
          "optional",
          "span",
          "stdexcept",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
            "spelling": "adaptive_context_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "limits",
          "memory",
          "optional",
          "span",
          "stdexcept",
          "utility",
          "vector"
        ],
        "quotes": []
      },
      "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": {
        "angles": [],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
            "spelling": "../../private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
            "spelling": "../../private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp"
          },
          {
            "inactive": "FLITZ_RAM_CLEAN_PHRASE_PROFILE=1",
            "resolved": null,
            "spelling": "self_phrase_lanes_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/context_rank_frame.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
            "spelling": "adaptive_context_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/context_rank_reference.hpp",
            "spelling": "context_rank_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/context_rank_frame.hpp",
            "spelling": "context_rank_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/context_rank_oracle.hpp",
            "spelling": "context_rank_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp",
            "spelling": "adaptive_context_oracle.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/context_rank_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "stdexcept",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/context_rank_reference.hpp",
            "spelling": "context_rank_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/context_rank_reference.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "limits",
          "span",
          "stdexcept",
          "vector"
        ],
        "quotes": []
      },
      "research/decimal_lane/context_rank/cr_jl_oracle.hpp": {
        "angles": [
          "algorithm",
          "functional",
          "memory",
          "new",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jl_types.hpp",
            "spelling": "cr_jl_types.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_jl_reference.hpp": {
        "angles": [
          "algorithm",
          "functional",
          "limits",
          "memory",
          "new",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jl_types.hpp",
            "spelling": "cr_jl_types.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_jl_types.hpp": {
        "angles": [
          "array",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "stdexcept",
          "vector"
        ],
        "quotes": []
      },
      "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "memory",
          "optional",
          "span",
          "type_traits",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
            "spelling": "cr_joint_schedule_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jl_reference.hpp",
            "spelling": "cr_jl_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "memory",
          "optional",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
            "spelling": "cr_joint_literal_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
            "spelling": "cr_joint_schedule_frame_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
            "spelling": "cr_jl_oracle.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "new",
          "optional",
          "span",
          "stdexcept",
          "utility",
          "variant"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
            "spelling": "cr_joint_residual_reference.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
            "spelling": "cr_joint_tail_frame.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": {
        "angles": [
          "string_view"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
            "spelling": "cr_joint_residual_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp",
            "spelling": "cr_joint_residual_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
            "spelling": "cr_joint_tail_frame_oracle.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "memory",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
            "spelling": "cr_joint_residual_reference.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
            "spelling": "cr_joint_schedule_oracle.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "bit",
          "cstddef",
          "cstdint",
          "memory",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
            "spelling": "cr_joint_schedule_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/context_rank_frame.hpp",
            "spelling": "context_rank_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
            "spelling": "cr_joint_schedule_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
            "spelling": "cr_joint_schedule_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
            "spelling": "cr_joint_schedule_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp",
            "spelling": "context_rank_frame_oracle.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "memory",
          "span",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
            "spelling": "cr_joint_schedule_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "bit",
          "cstddef",
          "cstdint",
          "limits",
          "memory",
          "span",
          "stdexcept",
          "utility",
          "vector"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
            "spelling": "../adaptive_context/adaptive_context_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "new",
          "optional",
          "span",
          "stdexcept",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
            "spelling": "cr_joint_literal_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jt_reference.hpp",
            "spelling": "cr_jt_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": {
        "angles": [
          "algorithm",
          "array",
          "atomic",
          "cstddef",
          "cstdint",
          "new",
          "optional",
          "span",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
            "spelling": "cr_joint_tail_frame.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
            "spelling": "cr_joint_literal_frame_oracle.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jt_oracle.hpp",
            "spelling": "cr_jt_oracle.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_jt_oracle.hpp": {
        "angles": [
          "algorithm",
          "memory",
          "new",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jt_types.hpp",
            "spelling": "cr_jt_types.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
            "spelling": "cr_jl_oracle.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_jt_reference.hpp": {
        "angles": [
          "algorithm",
          "memory",
          "new",
          "utility"
        ],
        "quotes": [
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jt_types.hpp",
            "spelling": "cr_jt_types.hpp"
          },
          {
            "inactive": null,
            "resolved": "research/decimal_lane/context_rank/cr_jl_reference.hpp",
            "spelling": "cr_jl_reference.hpp"
          }
        ]
      },
      "research/decimal_lane/context_rank/cr_jt_types.hpp": {
        "angles": [
          "array",
          "cstddef",
          "cstdint",
          "optional",
          "span",
          "stdexcept",
          "vector"
        ],
        "quotes": []
      },
      "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": {
        "angles": [
          "algorithm",
          "array",
          "cstddef",
          "cstdint",
          "limits",
          "span",
          "stdexcept",
          "utility",
          "vector"
        ],
        "quotes": []
      },
      "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": {
        "angles": [
          "algorithm",
          "array",
          "bit",
          "cstddef",
          "cstdint",
          "optional",
          "span"
        ],
        "quotes": []
      },
      "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": {
        "angles": [
          "array",
          "cstddef",
          "cstdint",
          "span",
          "stdexcept",
          "vector"
        ],
        "quotes": []
      }
    }
  }
}""")

MAX_DOCUMENT = 256 * 1024
MAX_ROLE_BYTES = 2 * 1024 * 1024
MAX_HELD_SOURCE = 8 * 1024 * 1024
MAX_HELD_EVIDENCE = 32 * 1024 * 1024
MAX_EVIDENCE_BODY = 16 * 1024 * 1024
MAX_DEPTH = 20
MAX_ROWS = 256
SHA = re.compile(r"[0-9a-f]{64}\Z")
TOKEN = re.compile(r"[A-Za-z0-9_.-]{1,128}\Z")
PART = re.compile(r"[A-Za-z0-9_.+-]{1,128}\Z")
DEVICE = re.compile(r"(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\Z", re.I)
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*("[^"]+"|<[^>]+>)[ \t]*(?://.*|/\*.*\*/)?$')
DIRECTIVE = re.compile(r"^[ \t]*#[ \t]*include(?:_next)?\b")
RAM_BRANCH = "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp"
RAM_OLD = "self_phrase_lanes_reference.hpp"
RAM_MACRO = "FLITZ_RAM_CLEAN_PHRASE_PROFILE=1"


class Hold(ValueError):
    """Fixed typed relation refusal; never include private paths or bytes."""


def need(ok, code):
    if not ok:
        raise Hold(code)


def canonical(value):
    return (json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False) + "\n").encode(
        "ascii"
    )


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def hexid(value, width):
    return (
        type(value) is str
        and len(value) == width
        and all(c in "0123456789abcdef" for c in value)
        and value != "0" * width
    )


def number(value, cap):
    return type(value) is int and 0 < value <= cap


def keys(value, names, code):
    need(type(value) is dict and set(value) == set(names), code)


def arr(value, cap, code):
    need(type(value) is list and len(value) <= cap, code)
    return value


def unique_strings(value, code):
    vals = arr(value, MAX_ROWS, code)
    need(all(type(v) is str for v in vals), code)
    need(len(set(vals)) == len(vals), code)
    return vals


def token(value):
    return type(value) is str and TOKEN.fullmatch(value) is not None


def path_ok(value):
    if type(value) is not str or not (1 <= len(value) <= 512) or "\\" in value:
        return False
    parts = value.split("/")
    return all(
        PART.fullmatch(p) and p not in (".", "..") and not p.endswith(".") and not DEVICE.fullmatch(p.split(".")[0])
        for p in parts
    )


def _depth(raw):
    level = 0
    quote = False
    escape = False
    for b in raw:
        if quote:
            if escape:
                escape = False
            elif b == 92:
                escape = True
            elif b == 34:
                quote = False
        elif b == 34:
            quote = True
        elif b in (91, 123):
            level += 1
            need(level <= MAX_DEPTH, "JSON_DEPTH")
        elif b in (93, 125):
            level -= 1
            need(level >= 0, "JSON_SHAPE")
    need(level == 0 and not quote, "JSON_SHAPE")


def _pairs(values):
    out = {}
    for k, v in values:
        need(type(k) is str and k not in out, "JSON_DUPLICATE")
        out[k] = v
    return out


def _integer(raw):
    need(len(raw) <= 9 and raw.isascii() and raw.isdecimal(), "JSON_NUMBER")
    return int(raw)


def _reject(_):
    raise Hold("JSON_NUMBER")


def doc(raw, approved):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_DOCUMENT, "DOCUMENT_BYTES")
    need(hexid(approved, 64) and sha(raw) == approved, "DOCUMENT_PIN")
    _depth(raw)
    try:
        value = json.loads(
            raw.decode("utf-8", "strict"),
            object_pairs_hook=_pairs,
            parse_int=_integer,
            parse_float=_reject,
            parse_constant=_reject,
        )
    except Hold:
        raise
    except (ValueError, UnicodeError, RecursionError):
        raise Hold("JSON_SHAPE") from None
    need(canonical(value) == raw, "JSON_CANONICAL")
    return value


def _source_pin(raw):
    prefix = b"blob " + str(len(raw)).encode("ascii") + b"\0"
    return (
        len(raw),
        sha(raw),
        hashlib.sha1(prefix + raw, usedforsecurity=False).hexdigest(),
        hashlib.sha256(prefix + raw).hexdigest(),
    )


def body_pin(raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_EVIDENCE_BODY, "BODY_BYTES")
    return [len(raw), sha(raw)]


def _pin_shape(pin):
    need(
        type(pin) is list and len(pin) == 2 and number(pin[0], MAX_EVIDENCE_BODY) and hexid(pin[1], 64),
        "BODY_PIN_SHAPE",
    )


def _held(held, pins, total_cap):
    need(type(held) is dict and len(held) == len(pins) and len(held) <= MAX_ROWS, "HELD_ROSTER")
    need(all(type(k) is str for k in held) and set(held) == set(pins), "HELD_ROSTER")
    total = 0
    for key, pin in pins.items():
        _pin_shape(pin)
        raw = held[key]
        need(type(raw) is bytes, "BODY_BYTES")
        need(len(raw) == pin[0] and total <= total_cap - len(raw), "BODY_EXTENT")
        total += len(raw)
        need(sha(raw) == pin[1], "BODY_PIN")


def _norm(path):
    parts = []
    for part in path.split("/"):
        if part == "..":
            if not parts:
                return None
            parts.pop()
        elif part not in ("", "."):
            parts.append(part)
    return "/".join(parts)


def _include_roots(repo):
    if repo.endswith("/FlitzZip"):
        return ("clean_product", "clean_product_create")
    if repo.endswith("/FlitzFS"):
        return ("src", "clean_product")
    return (
        "research/common_cpu_block",
        "research/decimal_lane/context_rank",
        "research/decimal_lane/adaptive_context",
        "research/decimal_lane/distance_class",
        "research/private_app_cpu/owned_clean_phrase",
        "",
    )


def _includes(repo, profile, held):
    observed = profile["includes"]
    sources = {r["path"] for r in profile["roles"] if r["kind"] in ("tu", "header")}
    need(type(observed) is dict and set(observed) == sources, "INCLUDE_ROSTER")
    graph = {}
    for path, want in observed.items():
        keys(want, ("angles", "quotes"), "INCLUDE_SHAPE")
        raw = held[path]
        try:
            src = raw.decode("utf-8", "strict")
        except UnicodeError:
            raise Hold("SOURCE_TEXT") from None
        quotes, angles = [], []
        for line in src.split("\n"):
            if not DIRECTIVE.match(line):
                continue
            match = INCLUDE.fullmatch(line)
            need(match is not None, "INCLUDE_LITERAL")
            item = match.group(1)
            if item.startswith('"'):
                quotes.append(item[1:-1])
            else:
                angles.append(item[1:-1])
        need(angles == want["angles"] and quotes == [x["spelling"] for x in want["quotes"]], "INCLUDE_LITERAL")
        peers = []
        for item in want["quotes"]:
            keys(item, ("spelling", "resolved", "inactive"), "INCLUDE_SHAPE")
            spelling = item["spelling"]
            if item["inactive"] is not None:
                need(
                    repo.endswith("/FlitzRAM")
                    and path == RAM_BRANCH
                    and spelling == RAM_OLD
                    and item["inactive"] == RAM_MACRO
                    and item["resolved"] is None
                    and "#if defined(FLITZ_RAM_CLEAN_PHRASE_PROFILE)\n#if FLITZ_RAM_CLEAN_PHRASE_PROFILE != 1" in src
                    and '#else\n#include "self_phrase_lanes_reference.hpp"' in src,
                    "INACTIVE_LEGACY",
                )
                continue
            parent = path.rsplit("/", 1)[0]
            options = {_norm(parent + "/" + spelling)}
            options.update(_norm((root + "/" if root else "") + spelling) for root in _include_roots(repo))
            hits = options & sources
            need(len(hits) == 1 and item["resolved"] in hits, "INCLUDE_CLOSURE")
            peers.append(item["resolved"])
        graph[path] = peers
    all_reachable = set()
    for target in profile["targets"]:
        closed = set()
        todo = [target["tu"]]
        while todo:
            path = todo.pop()
            if path not in closed:
                need(path in graph and len(closed) < MAX_ROWS, "INCLUDE_CLOSURE")
                closed.add(path)
                todo.extend(graph[path])
        need(sorted(closed) == target["source_deps"], "INCLUDE_CLOSURE")
        all_reachable.update(closed)
        if RAM_BRANCH in closed:
            need(target["defines"] == [RAM_MACRO], "CLEAN_MACRO")
    need(all_reachable == sources, "INCLUDE_CLOSURE")


def _profile(raw, approved, held):
    p = doc(raw, approved)
    keys(
        p,
        (
            "schema",
            "repo",
            "head",
            "tree",
            "format",
            "stage",
            "owner_grant",
            "release",
            "roles",
            "targets",
            "includes",
            "shipping_payload",
            "external_rights",
        ),
        "PROFILE_SCHEMA",
    )
    repo = p["repo"]
    need(type(repo) is str and repo in SKELETON, "PRODUCT")
    shape = SKELETON[repo]
    width = 64 if repo.endswith("/FlitzRAM") else 40
    need(
        p["schema"] == "flitz-clean-shipping-source-profile/1"
        and p["format"] == ("sha256" if width == 64 else "sha1")
        and hexid(p["head"], width)
        and hexid(p["tree"], width),
        "PROFILE_CONTEXT",
    )
    need(
        p["stage"] == "SOURCE_DEVELOPMENT_ONLY"
        and p["release"] == "HOLD"
        and p["owner_grant"] == "CONDITIONAL_ORIGINAL_ONLY_TITLE_UNASSESSED"
        and p["external_rights"] == "UNASSESSED"
        and p["shipping_payload"] == [],
        "NO_SHIPPING_TARGET",
    )
    roles = arr(p["roles"], MAX_ROWS, "SOURCE_ROSTER")
    expected = shape["roles"]
    need(len(roles) == len(expected), "SOURCE_ROSTER")
    seen = {}
    for row in roles:
        keys(row, ("path", "kind", "mode", "bytes", "sha256", "git1", "git256"), "SOURCE_ROW")
        path = row["path"]
        need(path_ok(path) and path not in seen and path in expected, "SOURCE_ROSTER")
        need(row["kind"] == expected[path] and row["mode"] == "100644", "ROLE_CLASS")
        need(
            number(row["bytes"], MAX_ROLE_BYTES)
            and hexid(row["sha256"], 64)
            and hexid(row["git1"], 40)
            and hexid(row["git256"], 64),
            "SOURCE_PIN_SHAPE",
        )
        seen[path] = row
    need(list(seen) == sorted(expected) and len({k.casefold() for k in seen}) == len(seen), "SOURCE_ROSTER")
    need(
        type(held) is dict and len(held) == len(seen) and all(type(k) is str for k in held) and set(held) == set(seen),
        "HELD_ROSTER",
    )
    total = 0
    for path, row in seen.items():
        raw_body = held[path]
        need(type(raw_body) is bytes, "BODY_BYTES")
        need(row["bytes"] == len(raw_body) and total <= MAX_HELD_SOURCE - len(raw_body), "BODY_EXTENT")
        total += len(raw_body)
        need(
            b"\r" not in raw_body
            and _source_pin(raw_body) == (row["bytes"], row["sha256"], row["git1"], row["git256"]),
            "BODY_PIN",
        )
    need(p["targets"] == shape["targets"], "TARGET_GRAPH")
    need(p["includes"] == shape["includes"], "INCLUDE_GRAPH")
    _includes(repo, p, held)
    return p


def result(stage):
    return {
        "state": stage,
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
    }


def observe_source(profile, approved, held):
    _profile(profile, approved, held)
    return result("SOURCE_RELATION_ONLY")


def _compile(p, profile_pin, raw, approved, held):
    c = doc(raw, approved)
    keys(c, ("schema", "profile", "tools", "rows"), "COMPILE_SCHEMA")
    need(c["schema"] == "flitz-clean-compile-relation/1" and c["profile"] == profile_pin, "COMPILE_CONTEXT")
    tools = arr(c["tools"], 16, "TOOL_ROSTER")
    ids = []
    pins = {}
    for row in tools:
        keys(row, ("id", "class", "evidence"), "TOOL_ROW")
        tid = row["id"]
        need(token(tid) and tid not in ids and row["class"] == "BUILD_ONLY", "TOOL_CLASS")
        ids.append(tid)
        pins["tool:" + tid] = row["evidence"]
    need(ids == sorted(ids) and len(ids) > 0, "TOOL_ROSTER")
    rows = arr(c["rows"], MAX_ROWS, "COMPILE_ROSTER")
    need(len(rows) == len(p["targets"]), "COMPILE_ROSTER")
    for row, target in zip(rows, p["targets"], strict=True):
        keys(row, ("target", "tu", "dependencies", "defines", "options", "tool", "object", "dep_report"), "COMPILE_ROW")
        tid = target["id"]
        need(row["target"] == tid and row["tu"] == target["tu"], "COMPILE_ROSTER")
        need(row["dependencies"] == target["source_deps"], "COMPILE_DEPENDENCIES")
        need(row["defines"] == target["defines"] and row["options"] == target["options"], "COMPILE_PROFILE")
        need(type(row["tool"]) is str and row["tool"] in ids, "COMPILE_TOOL")
        pins["object:" + tid] = row["object"]
        pins["dep:" + tid] = row["dep_report"]
    need({r["tool"] for r in rows} == set(ids), "TOOL_ROSTER")
    _held(held, pins, MAX_HELD_EVIDENCE)
    return c


def observe_compile(profile, approved, source_held, receipt, receipt_pin, held):
    p = _profile(profile, approved, source_held)
    _compile(p, approved, receipt, receipt_pin, held)
    return result("COMPILE_RELATION_ONLY")


def _link(p, profile_pin, c, compile_pin, raw, approved, held):
    link = doc(raw, approved)
    keys(
        link, ("schema", "profile", "compile", "rows", "runtime_members", "tool_shipped", "sdk_bindings"), "LINK_SCHEMA"
    )
    need(
        link["schema"] == "flitz-clean-link-relation/1"
        and link["profile"] == profile_pin
        and link["compile"] == compile_pin,
        "LINK_CONTEXT",
    )
    need(link["runtime_members"] == [], "RUNTIME_UNREVIEWED")
    need(link["tool_shipped"] == [], "TOOL_SHIPPED")
    rows = arr(link["rows"], MAX_ROWS, "LINK_ROSTER")
    need(len(rows) == len(p["targets"]), "LINK_ROSTER")
    cp = {r["target"]: r for r in c["rows"]}
    ids = {t["id"]: t for t in p["targets"]}
    pins = {}
    sdk = arr(link["sdk_bindings"], 16, "SDK_ROSTER")
    wanted_sdk = sorted({x for t in p["targets"] for x in t["system_links"]})
    sdk_pins = {}
    for binding in sdk:
        keys(binding, ("id", "class", "evidence"), "SDK_ROW")
        sid = binding["id"]
        need(
            type(sid) is str and sid in wanted_sdk and sid not in sdk_pins and binding["class"] == "SDK_IMPORT_BINDING",
            "SDK_ROSTER",
        )
        _pin_shape(binding["evidence"])
        sdk_pins[sid] = binding["evidence"]
        pins["sdk:" + sid] = binding["evidence"]
    need(list(sdk_pins) == wanted_sdk, "SDK_ROSTER")
    artifacts = {}
    for row, target in zip(rows, p["targets"], strict=True):
        keys(row, ("target", "inputs", "normal_imports", "delay_imports", "artifact", "native_report"), "LINK_ROW")
        need(row["target"] == target["id"], "LINK_ROSTER")
        _pin_shape(row["artifact"])
        artifacts[target["id"]] = row["artifact"]
    for row, target in zip(rows, p["targets"], strict=True):
        tid = target["id"]
        need(row["target"] == tid and all(t in ids for t in target["links"]), "LINK_ROSTER")
        expected = ["OBJECT:" + tid + ":" + cp[tid]["object"][1]]
        expected += ["TARGET:" + t + ":" + artifacts[t][1] for t in target["links"]]
        expected += ["SDK_IMPORT:" + x + ":" + sdk_pins[x][1] for x in target["system_links"]]
        values = unique_strings(row["inputs"], "LINK_INPUTS")
        need(not any(x.startswith("TOOL:") for x in values), "TOOL_SHIPPED")
        need(values == expected, "LINK_INPUTS")
        imports = [x.lower() + ".dll" for x in target["system_links"]]
        need(row["normal_imports"] == imports and row["delay_imports"] == [], "LINK_IMPORT_SCOPE")
        pins["artifact:" + tid] = row["artifact"]
        pins["native:" + tid] = row["native_report"]
    _held(held, pins, MAX_HELD_EVIDENCE)
    return link


def observe_link(
    profile, approved, source_held, compile_receipt, compile_pin, compile_held, link_receipt, link_pin, link_held
):
    p = _profile(profile, approved, source_held)
    c = _compile(p, approved, compile_receipt, compile_pin, compile_held)
    _link(p, approved, c, compile_pin, link_receipt, link_pin, link_held)
    return result("LINK_RELATION_ONLY")


def _payload_path(path):
    if not path_ok(path):
        return False
    parts = [t.casefold() for t in path.split("/")]
    return not any(
        x in (".github", "tools", "third_party", "tests", "research")
        or "agpl" in x
        or "fixture" in x
        or "contract" in x
        or x.endswith((".pdb", ".obj", ".lib", ".a"))
        for x in parts
    )


def observe_artifact(
    profile,
    approved,
    source_held,
    compile_receipt,
    compile_pin,
    compile_held,
    link_receipt,
    link_pin,
    link_held,
    artifact_receipt,
    artifact_pin,
    artifact_held,
):
    p = _profile(profile, approved, source_held)
    c = _compile(p, approved, compile_receipt, compile_pin, compile_held)
    _link(p, approved, c, compile_pin, link_receipt, link_pin, link_held)
    a = doc(artifact_receipt, artifact_pin)
    keys(a, ("schema", "profile", "link", "payload"), "ARTIFACT_SCHEMA")
    need(
        a["schema"] == "flitz-clean-artifact-relation/1" and a["profile"] == approved and a["link"] == link_pin,
        "ARTIFACT_CONTEXT",
    )
    rows = arr(a["payload"], MAX_ROWS, "PAYLOAD_ROSTER")
    seen = set()
    for row in rows:
        keys(row, ("path", "kind", "pin"), "PAYLOAD_ROW")
        path = row["path"]
        need(_payload_path(path) and row["kind"] in ("PRODUCT", "NOTICE", "MANIFEST"), "PAYLOAD_FORBIDDEN")
        need(path.casefold() not in seen, "PAYLOAD_ROSTER")
        seen.add(path.casefold())
        _pin_shape(row["pin"])
    need(not rows and p["shipping_payload"] == [], "NO_SHIPPING_TARGET")
    _held(artifact_held, {}, MAX_HELD_EVIDENCE)
    return result("EMPTY_PAYLOAD_RELATION_ONLY")


def observe_notice(
    profile,
    approved,
    source_held,
    compile_receipt,
    compile_pin,
    compile_held,
    link_receipt,
    link_pin,
    link_held,
    notice_plan,
    notice_plan_pin,
    observation,
    observation_pin,
    held,
):
    p = _profile(profile, approved, source_held)
    c = _compile(p, approved, compile_receipt, compile_pin, compile_held)
    _link(p, approved, c, compile_pin, link_receipt, link_pin, link_held)
    plan = doc(notice_plan, notice_plan_pin)
    keys(plan, ("schema", "profile", "link", "components", "required", "rights", "sdk_notice_status"), "NOTICE_PLAN")
    need(
        plan["schema"] == "flitz-clean-notice-plan/2" and plan["profile"] == approved and plan["link"] == link_pin,
        "NOTICE_CONTEXT",
    )
    target_ids = {"TARGET:" + t["id"] for t in p["targets"]}
    sdk_ids = {"SDK_IMPORT:" + x for t in p["targets"] for x in t["system_links"]}
    components = sorted(target_ids | sdk_ids)
    need(plan["components"] == components, "NOTICE_COMPONENTS")
    sdk_status = [{"component": key, "status": "SDK_IMPORT_BINDING_ONLY_UNASSESSED"} for key in sorted(sdk_ids)]
    need(plan["sdk_notice_status"] == sdk_status, "SDK_NOTICE_STATUS")
    need(
        plan["rights"]
        == {
            "title": "UNASSESSED",
            "retail_terms": "UNASSESSED",
            "runtime": "UNASSESSED",
            "fees": "UNASSESSED",
            "signing": "UNASSESSED",
            "store": "UNASSESSED",
        },
        "RIGHTS_UNASSESSED",
    )
    required = arr(plan["required"], MAX_ROWS, "NOTICE_ROSTER")
    seen = {}
    covered = set()
    for row in required:
        keys(row, ("path", "components", "pin"), "NOTICE_ROW")
        path = row["path"]
        need(
            _payload_path(path)
            and (path.startswith("notices/") or path == "LICENSE")
            and path not in seen
            and not any(k.casefold() == path.casefold() for k in seen),
            "NOTICE_PATH",
        )
        comp = unique_strings(row["components"], "NOTICE_COMPONENTS")
        need(comp == sorted(comp) and len(comp) > 0 and set(comp) <= set(components), "NOTICE_COMPONENTS")
        covered.update(comp)
        _pin_shape(row["pin"])
        seen[path] = row["pin"]
    need(list(seen) == sorted(seen) and target_ids <= covered, "NOTICE_OMISSION")
    observed = doc(observation, observation_pin)
    keys(observed, ("schema", "plan", "rows"), "NOTICE_OBSERVATION")
    need(
        observed["schema"] == "flitz-clean-notice-relation/1" and observed["plan"] == notice_plan_pin, "NOTICE_CONTEXT"
    )
    rows = arr(observed["rows"], MAX_ROWS, "NOTICE_ROSTER")
    need(rows == [{"path": path, "pin": pin} for path, pin in seen.items()], "NOTICE_ROSTER")
    _held(held, seen, MAX_HELD_EVIDENCE)
    out = result("NOTICE_RELATION_ONLY")
    out["sdk_notice_status"] = sdk_status
    return out
