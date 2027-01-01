"""Frozen invented controls for the common clean-shipping relations."""

import copy
import hashlib
import json
import unittest

import flitz_clean_shipping_closure as gate

FIXTURES = json.loads(
    r"""{
  "FlitzZip": {
    "profile": {
      "external_rights": "UNASSESSED",
      "format": "sha1",
      "head": "1111111111111111111111111111111111111111",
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
      },
      "owner_grant": "CONDITIONAL_ORIGINAL_ONLY_TITLE_UNASSESSED",
      "release": "HOLD",
      "repo": "strmt7/FlitzZip",
      "roles": [
        {
          "bytes": 40,
          "git1": "8f93c95a1b8033738dbc00b55fd085c51b0052f0",
          "git256": "1bce1a5603ea2a0d95251eba47988cd74dc52e83986160c962966d9d638da2d3",
          "kind": "governance",
          "mode": "100644",
          "path": ".gitattributes",
          "sha256": "219e0ea679d39183ed804e9b872f4fdca5e67b58f496815cad09cf17d041af39"
        },
        {
          "bytes": 33,
          "git1": "c288fdd15717f5f7eb6f28eeb5d7e631bf2ae996",
          "git256": "24bc5c5fd15dfbad83f6c650042ae906ec3e2747e4cf6a483047d5393c0a1417",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSE",
          "sha256": "34053ef874832f6b4f20e6126b09fde61d2b9ddb9558999d616c6ff62cb648e2"
        },
        {
          "bytes": 63,
          "git1": "72c9d72d69433fd0353a244fb44260a6936dce1d",
          "git256": "deb811bc5cf2d72bb51c1dab33e6691dc1a8526d792d1f7e0bf6e1ff06232058",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "LICENSES/AGPL-3.0-historical-root.txt",
          "sha256": "2f20a664bc5e8f13c4e8731d8034e55b4598410ab26c41021d30452fe6728d73"
        },
        {
          "bytes": 47,
          "git1": "b4e02c30e7356feb217a4d70bbbbd7bf183fc868",
          "git256": "9bdf22320a13f63dcd1e8cc128a9a4d49902f5e14cf6bd5fc248be999b1795a8",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "LICENSES/AGPL-3.0.txt",
          "sha256": "a2768eefdaa248021f95034c30845834c4702c5ba54f45a1fa62e79f455a5a9b"
        },
        {
          "bytes": 62,
          "git1": "81e308fc252dfda16603a1779646b13c2939e74b",
          "git256": "b71273882d0843f27149408d599fc26010c34b3dac19e2e8330d8fe43e891fa4",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSES/Flitz-Noncommercial-1.0.txt",
          "sha256": "43242c405949af20e434702b5b7e6e1132498d710736836e39e9cd6043e901e6"
        },
        {
          "bytes": 38,
          "git1": "26c6f0aa3ccf04a75d466ea2f32267e6ce001b72",
          "git256": "b623650adacf304325eb945cec0cfabc5a17fd30c1988d4a679f4a47ea48bf20",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSING.md",
          "sha256": "8b3294244c0d6254d5bfa4fe7c96e8a36fe218daf64499703dae3307eb018d54"
        },
        {
          "bytes": 54,
          "git1": "0552fa79c0027427ccd871c94f4e444a2d2e5aa4",
          "git256": "d25104fff88ac35d26e9ee7dac16e2b1c569bf67c2d580775f98626f715f6a5d",
          "kind": "build",
          "mode": "100644",
          "path": "clean_product/CMakeLists.txt",
          "sha256": "649315ec35664192fc6ff5334f04bf1a23a2db4498e08609ef68d24a76f1893f"
        },
        {
          "bytes": 188,
          "git1": "08eca8f0042fd89f7337f70ba7a1d37e8c958249",
          "git256": "ca0e67dc4c757c47a223c68c3770dafe1cf68e44600df8d24719be873863b6fe",
          "kind": "tu",
          "mode": "100644",
          "path": "clean_product/flzip_raw_core.cpp",
          "sha256": "111a1b9d33547450f37433efc91c427036600a3742c5b5c34eff4221aef0d03a"
        },
        {
          "bytes": 130,
          "git1": "af2add96debf97659196d6f98b4594745219bb49",
          "git256": "38347caae4232d309bb5764a5eeafa8fed987e5ca16c5bae0212f754fa93c7c9",
          "kind": "header",
          "mode": "100644",
          "path": "clean_product/flzip_raw_core.hpp",
          "sha256": "d8797130239a5341fef3c5a2a5ba8dba980717e56439be3faf9d82522ee95814"
        },
        {
          "bytes": 105,
          "git1": "ced494c9ce815ef3895680b4576bec940103da7a",
          "git256": "4fe1e26b9593e9c483e61f0a82e9a783933730570e3219142c5810596ea70767",
          "kind": "tu",
          "mode": "100644",
          "path": "clean_product/flzip_raw_extract.cpp",
          "sha256": "1be6ac4d07b21079d3584157fd62bd3eb43a13535821c3ec3b26c2a0ef9bec58"
        },
        {
          "bytes": 186,
          "git1": "6f6e3b0f258d067d248e63f14ea69853d69c667b",
          "git256": "dd693cafafb909f9c9f96b859489ccbfcc43a0d2302f4cfc3644ca12c6e12642",
          "kind": "header",
          "mode": "100644",
          "path": "clean_product/flzip_raw_extract.hpp",
          "sha256": "8998a3f1ef22e3a52a6c06df1672f4f567f7e5b529bb5ffd078b7dd340be2ebe"
        },
        {
          "bytes": 167,
          "git1": "6723e0ecacfa104a6009b9fbca8a5a3655a1ead7",
          "git256": "43ceb070335324a162cf3a19b285feb743cbe9b3a92c35f92d6ce78adb4e1d77",
          "kind": "header",
          "mode": "100644",
          "path": "clean_product/flzip_raw_extract_controller.hpp",
          "sha256": "ef82eaa1eaac706a224b28857207137974f454a90316bbc42b814e685aaa80ea"
        },
        {
          "bytes": 188,
          "git1": "60e7ece7c99307b52d3222d1ba69c31445b99d40",
          "git256": "89c0ea06ead7a1e2f01c40371898b0fd0cdc2e2d607ab66802e94843c87a420f",
          "kind": "tu",
          "mode": "100644",
          "path": "clean_product/flzip_raw_multi.cpp",
          "sha256": "557afa9afa5ccfe880a7ce4c456b1b112bbd1d6004e0ddb4c783bc06cd4a71c3"
        },
        {
          "bytes": 171,
          "git1": "43aa79a188a9029dffe46cb949bb87f1d9fd3ac7",
          "git256": "ce36e6840f810fd4098e4f0ae79826e451b005b9cd56878ada0565064ce8c3fe",
          "kind": "header",
          "mode": "100644",
          "path": "clean_product/flzip_raw_multi.hpp",
          "sha256": "a72d9ba4797340cb07b68ff052d911fa0d86fd15c0cde6d24d80cbb78bfef24f"
        },
        {
          "bytes": 61,
          "git1": "d5536b7d42497025b36cc455f677d06316a3b9a0",
          "git256": "5c6e56fa8566b6cc8e163df36a7779a58f7473a0989539d5e888e7fae987dd76",
          "kind": "build",
          "mode": "100644",
          "path": "clean_product_create/CMakeLists.txt",
          "sha256": "455137aecd49c5832743be84c6d05453b07d88133aed6b2f4156a1d254bd3a7a"
        },
        {
          "bytes": 110,
          "git1": "b71062de20aedf600634be69da71122b1c8c3413",
          "git256": "705c8065babe3528d2edd5e6d560e79e14697b51075239667c1bf5d5bf322a40",
          "kind": "tu",
          "mode": "100644",
          "path": "clean_product_create/flzip_raw_create.cpp",
          "sha256": "ef2e90b90fa04e0dd9f259111996ab2925e281105051dc5167dd73d046cf7009"
        },
        {
          "bytes": 210,
          "git1": "155b205583bc64ff708d226e44f33f5f79721ca3",
          "git256": "4eae77fa9864a25c9ee7356b8402dc0ee001a4bde3a9c2810d275160c03e5d0b",
          "kind": "header",
          "mode": "100644",
          "path": "clean_product_create/flzip_raw_create.hpp",
          "sha256": "dc845acd3e7dbdd1175838fce31b44befbfa790f08b3d143b2eaf2653c63196a"
        },
        {
          "bytes": 209,
          "git1": "250ccf3f41f6d732217c65a7792d6c40c7a4521b",
          "git256": "3754747005a98ae53554c5407e58e6af7984877706251019d7a0030fb3b724a6",
          "kind": "header",
          "mode": "100644",
          "path": "clean_product_create/flzip_raw_create_controller.hpp",
          "sha256": "ad66de894542e73ac10233418159908f563f497017bc9a1e8273fc0da60f2414"
        },
        {
          "bytes": 45,
          "git1": "0acda6f6e795b870256c21f63646e654ba27965d",
          "git256": "1f5596b7cf5e3e4bcd7c8a4d57e0eff6ef28af3516523b6614f45bf28abe5601",
          "kind": "governance",
          "mode": "100644",
          "path": "docs/third-party.md",
          "sha256": "5899dd0a70eb533cf357e4af918200af40dd60853845ac881cb6770d752e4799"
        },
        {
          "bytes": 65,
          "git1": "f47c10f7764cb9bdeff6860ad6cd71080c5e0c2d",
          "git256": "392647ca00173febb6839d1a4158c78bfc274f9aa95ad4fe68f52d019188c104",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "resources/licenses/license-notices.json",
          "sha256": "66d9efa911a46838502f4f57791a15ad903804f6d6fd3151530e655af93c5b55"
        },
        {
          "bytes": 81,
          "git1": "26c23b7bbe891feed9e5e2e5fe159cd5d2164206",
          "git256": "3f8b0beb7e8f949404139e7ae3296726c35d4cee5bc81cfc1b8d47a130789d3b",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "resources/licenses/store-candidate-license-notices.json",
          "sha256": "394b63fad9bc10385db6d8977e8d852699aaa5a7beb75b83cc8f0e21fa063f49"
        },
        {
          "bytes": 84,
          "git1": "3c8c1fc2843907cb866e51add01dd0fc8718e0bd",
          "git256": "749410906a040abe19db9798b5720ded1a4b156d3f3e6ad91d93c8871125509f",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "resources/store/original-store-candidate-payload-plan.json",
          "sha256": "28f7ea8993a926bf30d45d61e22b750e5d9ffc55de2af36542b2f9fee55a68ea"
        },
        {
          "bytes": 92,
          "git1": "d1b86e3547bdfea2eccf08407fc11fe0b0861e6c",
          "git256": "67d2b11733acede6d25a40605a3063dedf1424e723130c75e6432468ccf3f6a3",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "resources/store/original-store-classic-candidate-payload-plan.json",
          "sha256": "42337935ab30ce7e60839be14131279c6f7f7879a778ca670395b4dfd12cccbd"
        },
        {
          "bytes": 62,
          "git1": "d554bed60d02e947ba2e526b080caf77d4a0d99d",
          "git256": "07878d1daab7169c4c0388821b088bd48b981ac540a796dd8cc1125399d5ff8a",
          "kind": "development_tool",
          "mode": "100644",
          "path": "tools/ci/flitz_license_provenance.py",
          "sha256": "7471ab1e371447781a77bd8cf4a3b6bba3465baea646b8f56c74ec39909f7a3e"
        }
      ],
      "schema": "flitz-clean-shipping-source-profile/1",
      "shipping_payload": [],
      "stage": "SOURCE_DEVELOPMENT_ONLY",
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
      "tree": "2222222222222222222222222222222222222222"
    },
    "held": {
      ".gitattributes": "// invented fixture role .gitattributes\n",
      "LICENSE": "// invented fixture role LICENSE\n",
      "LICENSES/AGPL-3.0-historical-root.txt": "// invented fixture role LICENSES/AGPL-3.0-historical-root.txt\n",
      "LICENSES/AGPL-3.0.txt": "// invented fixture role LICENSES/AGPL-3.0.txt\n",
      "LICENSES/Flitz-Noncommercial-1.0.txt": "// invented fixture role LICENSES/Flitz-Noncommercial-1.0.txt\n",
      "LICENSING.md": "// invented fixture role LICENSING.md\n",
      "clean_product/CMakeLists.txt": "// invented fixture role clean_product/CMakeLists.txt\n",
      "clean_product/flzip_raw_core.cpp": "// invented fixture role clean_product/flzip_raw_core.cpp\n"""
    r"""#include \"flzip_raw_core.hpp\"\n#include <algorithm>\n#include <functional>\n#include <new>\n"""
    r"""#include <string_view>\n#include <utility>\n",
      "clean_product/flzip_raw_core.hpp": "// invented fixture role clean_product/flzip_raw_core.hpp\n"""
    r"""#include <cstddef>\n#include <cstdint>\n#include <span>\n#include <vector>\n",
      "clean_product/flzip_raw_extract.cpp": "// invented fixture role clean_product/flzip_raw_extract.cp"""
    r"""p\n#include \"flzip_raw_extract_controller.hpp\"\n",
      "clean_product/flzip_raw_extract.hpp": "// invented fixture role clean_product/flzip_raw_extract.hp"""
    r"""p\n#include \"flzip_raw_multi.hpp\"\n#include <array>\n#include <cstddef>\n#include <cstdint>\n"""
    r"""#include <span>\n#include <string_view>\n",
      "clean_product/flzip_raw_extract_controller.hpp": "// invented fixture role """
    r"""clean_product/flzip_raw_extract_controller.hpp\n#include \"flzip_raw_extract.hpp\"\n#include """
    r"""<algorithm>\n#include <type_traits>\n#include <vector>\n",
      "clean_product/flzip_raw_multi.cpp": "// invented fixture role clean_product/flzip_raw_multi.cpp\n"""
    r"""#include \"flzip_raw_multi.hpp\"\n#include <algorithm>\n#include <functional>\n#include <new>\n"""
    r"""#include <stdexcept>\n#include <utility>\n",
      "clean_product/flzip_raw_multi.hpp": "// invented fixture role clean_product/flzip_raw_multi.hpp\n"""
    r"""#include <array>\n#include <cstddef>\n#include <cstdint>\n#include <span>\n#include <string_view>\n"""
    r"""#include <vector>\n",
      "clean_product_create/CMakeLists.txt": "// invented fixture role clean_product_create/CMakeLists.txt\n",
      "clean_product_create/flzip_raw_create.cpp": "// invented fixture role """
    r"""clean_product_create/flzip_raw_create.cpp\n#include \"flzip_raw_create_controller.hpp\"\n",
      "clean_product_create/flzip_raw_create.hpp": "// invented fixture role """
    r"""clean_product_create/flzip_raw_create.hpp\n#include \"flzip_raw_multi.hpp\"\n#include <array>\n"""
    r"""#include <cstddef>\n#include <cstdint>\n#include <span>\n#include <string_view>\n#include <vector>\n",
      "clean_product_create/flzip_raw_create_controller.hpp": "// invented fixture role """
    r"""clean_product_create/flzip_raw_create_controller.hpp\n#include \"flzip_raw_create.hpp\"\n#include """
    r"""<algorithm>\n#include <type_traits>\n#include <new>\n#include <stdexcept>\n#include <utility>\n",
      "docs/third-party.md": "// invented fixture role docs/third-party.md\n",
      "resources/licenses/license-notices.json": "// invented fixture role resources/licenses/license-notices.json\n",
      "resources/licenses/store-candidate-license-notices.json": "// invented fixture role """
    r"""resources/licenses/store-candidate-license-notices.json\n",
      "resources/store/original-store-candidate-payload-plan.json": "// invented fixture role """
    r"""resources/store/original-store-candidate-payload-plan.json\n",
      "resources/store/original-store-classic-candidate-payload-plan.json": "// invented fixture role """
    r"""resources/store/original-store-classic-candidate-payload-plan.json\n",
      "tools/ci/flitz_license_provenance.py": "// invented fixture role tools/ci/flitz_license_provenance.py\n"
    },
    "sha": "57c7a40d78e37fa0ccc32c5cd1a3347f3c427438c0ed778269c26d6483efda00"
  },
  "FlitzFS": {
    "profile": {
      "external_rights": "UNASSESSED",
      "format": "sha1",
      "head": "1111111111111111111111111111111111111111",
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
      },
      "owner_grant": "CONDITIONAL_ORIGINAL_ONLY_TITLE_UNASSESSED",
      "release": "HOLD",
      "repo": "strmt7/FlitzFS",
      "roles": [
        {
          "bytes": 40,
          "git1": "8f93c95a1b8033738dbc00b55fd085c51b0052f0",
          "git256": "1bce1a5603ea2a0d95251eba47988cd74dc52e83986160c962966d9d638da2d3",
          "kind": "governance",
          "mode": "100644",
          "path": ".gitattributes",
          "sha256": "219e0ea679d39183ed804e9b872f4fdca5e67b58f496815cad09cf17d041af39"
        },
        {
          "bytes": 33,
          "git1": "c288fdd15717f5f7eb6f28eeb5d7e631bf2ae996",
          "git256": "24bc5c5fd15dfbad83f6c650042ae906ec3e2747e4cf6a483047d5393c0a1417",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSE",
          "sha256": "34053ef874832f6b4f20e6126b09fde61d2b9ddb9558999d616c6ff62cb648e2"
        },
        {
          "bytes": 47,
          "git1": "b4e02c30e7356feb217a4d70bbbbd7bf183fc868",
          "git256": "9bdf22320a13f63dcd1e8cc128a9a4d49902f5e14cf6bd5fc248be999b1795a8",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "LICENSES/AGPL-3.0.txt",
          "sha256": "a2768eefdaa248021f95034c30845834c4702c5ba54f45a1fa62e79f455a5a9b"
        },
        {
          "bytes": 62,
          "git1": "81e308fc252dfda16603a1779646b13c2939e74b",
          "git256": "b71273882d0843f27149408d599fc26010c34b3dac19e2e8330d8fe43e891fa4",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSES/Flitz-Noncommercial-1.0.txt",
          "sha256": "43242c405949af20e434702b5b7e6e1132498d710736836e39e9cd6043e901e6"
        },
        {
          "bytes": 38,
          "git1": "26c6f0aa3ccf04a75d466ea2f32267e6ce001b72",
          "git256": "b623650adacf304325eb945cec0cfabc5a17fd30c1988d4a679f4a47ea48bf20",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSING.md",
          "sha256": "8b3294244c0d6254d5bfa4fe7c96e8a36fe218daf64499703dae3307eb018d54"
        },
        {
          "bytes": 54,
          "git1": "0552fa79c0027427ccd871c94f4e444a2d2e5aa4",
          "git256": "d25104fff88ac35d26e9ee7dac16e2b1c569bf67c2d580775f98626f715f6a5d",
          "kind": "build",
          "mode": "100644",
          "path": "clean_product/CMakeLists.txt",
          "sha256": "649315ec35664192fc6ff5334f04bf1a23a2db4498e08609ef68d24a76f1893f"
        },
        {
          "bytes": 423,
          "git1": "cee3bebf76ac8215b3fd0937c2bdb81cd9c436d7",
          "git256": "e424c67c455be834dfc648079c480ca906f6af69933ef9b1c92bd671a0df34af",
          "kind": "tu",
          "mode": "100644",
          "path": "clean_product/windows_file_cli.cpp",
          "sha256": "6be2603b1068ce580a47a8f5b1e28d1f6d08f092f7031236411dd90d7218004e"
        },
        {
          "bytes": 50,
          "git1": "bd5a722e358c25d02f599656060a72e05ae1f9b5",
          "git256": "24b79d3d145426480df1d93932d8bafa6fb64ed9e898f823533c79b700296fb0",
          "kind": "governance",
          "mode": "100644",
          "path": "docs/DEPENDENCY_AUDIT.md",
          "sha256": "183f58525886573e6c706da7a64b9568440ccf11dfd3c1b98f4f9e2cc53a4cbe"
        },
        {
          "bytes": 80,
          "git1": "90988527446db6880a0946ddf0de8592e6a5d958",
          "git256": "81da926ce5de1ea8f91bb9b659b7277a5f27a889de0a7407d82de692e054fb39",
          "kind": "tu",
          "mode": "100644",
          "path": "src/clean_file_core.cpp",
          "sha256": "fc2aa50e24758440bcbe90a3f203aeb86370d899c79c7fa4deaa33103af395f2"
        },
        {
          "bytes": 119,
          "git1": "c60898c3b02fefa2c8686f803cf479c24ca9e47e",
          "git256": "6e94614a3689d93f1cae9af6d4342014ec61e9b51fddc6073d4c42ecf690b2c9",
          "kind": "header",
          "mode": "100644",
          "path": "src/clean_file_core.hpp",
          "sha256": "58696161d2862bf34acb27a37950cbd70892e767c58f1c218d4f729ab0e2f33c"
        },
        {
          "bytes": 279,
          "git1": "631e80b2e274a1e38a9265e4567b2c09b75a1d10",
          "git256": "769c7a89f778ae572f69ba9d70ca492e03bf9c71871930c70838931d29bb758f",
          "kind": "header",
          "mode": "100644",
          "path": "src/clean_generation.hpp",
          "sha256": "ce12a0f7b72452f1d665c0476ee488a5b4a56016b6502d2aac77a6ade2786626"
        },
        {
          "bytes": 208,
          "git1": "061e89d15dde8e8d43359125aa8c0236ac610498",
          "git256": "854d5e8293d28a5104f6fff672845b519ed7a620e602e83f05baa4b12b494460",
          "kind": "header",
          "mode": "100644",
          "path": "src/clean_generation_recovery.hpp",
          "sha256": "de379301c541a9987c74cbc7bb7daecc235e88d0a03c3793e1bba19ab67b5e6c"
        },
        {
          "bytes": 232,
          "git1": "43c0f7c14a4027aa64a849784cf5f8a6ca096f6e",
          "git256": "04846b9bbe4e305d756b7dc0f5265e96673751eaedb4ce715b713ffc724cf6c7",
          "kind": "header",
          "mode": "100644",
          "path": "src/framed_prefix_block_research.hpp",
          "sha256": "778356c5bb94584d186b47c75239d26fba528fd6546972cf7a1fa2f80c494aea"
        },
        {
          "bytes": 62,
          "git1": "d554bed60d02e947ba2e526b080caf77d4a0d99d",
          "git256": "07878d1daab7169c4c0388821b088bd48b981ac540a796dd8cc1125399d5ff8a",
          "kind": "development_tool",
          "mode": "100644",
          "path": "tools/ci/flitz_license_provenance.py",
          "sha256": "7471ab1e371447781a77bd8cf4a3b6bba3465baea646b8f56c74ec39909f7a3e"
        }
      ],
      "schema": "flitz-clean-shipping-source-profile/1",
      "shipping_payload": [],
      "stage": "SOURCE_DEVELOPMENT_ONLY",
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
      "tree": "2222222222222222222222222222222222222222"
    },
    "held": {
      ".gitattributes": "// invented fixture role .gitattributes\n",
      "LICENSE": "// invented fixture role LICENSE\n",
      "LICENSES/AGPL-3.0.txt": "// invented fixture role LICENSES/AGPL-3.0.txt\n",
      "LICENSES/Flitz-Noncommercial-1.0.txt": "// invented fixture role LICENSES/Flitz-Noncommercial-1.0.txt\n",
      "LICENSING.md": "// invented fixture role LICENSING.md\n",
      "clean_product/CMakeLists.txt": "// invented fixture role clean_product/CMakeLists.txt\n",
      "clean_product/windows_file_cli.cpp": "// invented fixture role clean_product/windows_file_cli.cpp"""
    r"""\n#include \"clean_file_core.hpp\"\n#include \"clean_generation_recovery.hpp\"\n#include """
    r"""<windows.h>\n#include <aclapi.h>\n#include <algorithm>\n#include <array>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <cstdio>\n#include <cstring>\n#include <iterator>\n#include <limits>\n"""
    r"""#include <stdexcept>\n#include <string>\n#include <string_view>\n#include <utility>\n#include <vector>\n",
      "docs/DEPENDENCY_AUDIT.md": "// invented fixture role docs/DEPENDENCY_AUDIT.md\n",
      "src/clean_file_core.cpp": "// invented fixture role src/clean_file_core.cpp\n#include \"clean_file_core.hpp\"\n",
      "src/clean_file_core.hpp": "// invented fixture role src/clean_file_core.hpp\n#include """
    r"""\"clean_generation.hpp\"\n#include <cstddef>\n#include <cstdint>\n",
      "src/clean_generation.hpp": "// invented fixture role src/clean_generation.hpp\n#include """
    r"""\"framed_prefix_block_research.hpp\"\n#include <algorithm>\n#include <array>\n#include <bit>\n"""
    r"""#include <cstddef>\n#include <cstdint>\n#include <optional>\n#include <span>\n#include <stdexcept>\n"""
    r"""#include <utility>\n#include <vector>\n",
      "src/clean_generation_recovery.hpp": "// invented fixture role src/clean_generation_recovery.hpp\n"""
    r"""#include \"clean_generation.hpp\"\n#include <algorithm>\n#include <array>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <optional>\n#include <stdexcept>\n",
      "src/framed_prefix_block_research.hpp": "// invented fixture role src/framed_prefix_block_research."""
    r"""hpp\n#include <algorithm>\n#include <array>\n#include <cstddef>\n#include <cstdint>\n#include """
    r"""<optional>\n#include <span>\n#include <stdexcept>\n#include <utility>\n#include <vector>\n",
      "tools/ci/flitz_license_provenance.py": "// invented fixture role tools/ci/flitz_license_provenance.py\n"
    },
    "sha": "bd9e8631e94abbd22c9bd4a0dd4098d7af362f097da96535fc887214b81c9fb9"
  },
  "FlitzRAM": {
    "profile": {
      "external_rights": "UNASSESSED",
      "format": "sha1",
      "head": "1111111111111111111111111111111111111111",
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
      },
      "owner_grant": "CONDITIONAL_ORIGINAL_ONLY_TITLE_UNASSESSED",
      "release": "HOLD",
      "repo": "strmt7/FlitzRAM",
      "roles": [
        {
          "bytes": 40,
          "git1": "8f93c95a1b8033738dbc00b55fd085c51b0052f0",
          "git256": "1bce1a5603ea2a0d95251eba47988cd74dc52e83986160c962966d9d638da2d3",
          "kind": "governance",
          "mode": "100644",
          "path": ".gitattributes",
          "sha256": "219e0ea679d39183ed804e9b872f4fdca5e67b58f496815cad09cf17d041af39"
        },
        {
          "bytes": 33,
          "git1": "c288fdd15717f5f7eb6f28eeb5d7e631bf2ae996",
          "git256": "24bc5c5fd15dfbad83f6c650042ae906ec3e2747e4cf6a483047d5393c0a1417",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSE",
          "sha256": "34053ef874832f6b4f20e6126b09fde61d2b9ddb9558999d616c6ff62cb648e2"
        },
        {
          "bytes": 47,
          "git1": "b4e02c30e7356feb217a4d70bbbbd7bf183fc868",
          "git256": "9bdf22320a13f63dcd1e8cc128a9a4d49902f5e14cf6bd5fc248be999b1795a8",
          "kind": "legacy_governance",
          "mode": "100644",
          "path": "LICENSES/AGPL-3.0.txt",
          "sha256": "a2768eefdaa248021f95034c30845834c4702c5ba54f45a1fa62e79f455a5a9b"
        },
        {
          "bytes": 62,
          "git1": "81e308fc252dfda16603a1779646b13c2939e74b",
          "git256": "b71273882d0843f27149408d599fc26010c34b3dac19e2e8330d8fe43e891fa4",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSES/Flitz-Noncommercial-1.0.txt",
          "sha256": "43242c405949af20e434702b5b7e6e1132498d710736836e39e9cd6043e901e6"
        },
        {
          "bytes": 38,
          "git1": "26c6f0aa3ccf04a75d466ea2f32267e6ce001b72",
          "git256": "b623650adacf304325eb945cec0cfabc5a17fd30c1988d4a679f4a47ea48bf20",
          "kind": "governance",
          "mode": "100644",
          "path": "LICENSING.md",
          "sha256": "8b3294244c0d6254d5bfa4fe7c96e8a36fe218daf64499703dae3307eb018d54"
        },
        {
          "bytes": 49,
          "git1": "a27987d6a1dfa5c2999b0a33308f6b2eed3db093",
          "git256": "166ec2b44cf62070277a2396a54e1ec90593f9034f63b7bbfc4abe76f1231789",
          "kind": "governance",
          "mode": "100644",
          "path": "RELEASE-DEPENDENCIES.md",
          "sha256": "1c18f8f6b469b2c72dc2b5701e6c64d4c836095a1025db0cf39f802e868416af"
        },
        {
          "bytes": 66,
          "git1": "1f7137f4e7719f4e419d83b8f55af19890582396",
          "git256": "48bc50f353d8888163308961c8db345a4ed6b74302fe827d2e20eaa6e31e984d",
          "kind": "build",
          "mode": "100644",
          "path": "research/common_cpu_block/CMakeLists.txt",
          "sha256": "f68784ab8edef3c3d8b430d54f66b23088c090b110c20b193ea362d6c6a67de2"
        },
        {
          "bytes": 646,
          "git1": "af84026445755f545cf88dd52d397cb3d36a355e",
          "git256": "896969449dcf5b7fb67321b58714214e96f66a059b22331d9c7721c06cc4fef2",
          "kind": "tu",
          "mode": "100644",
          "path": "research/common_cpu_block/block_codec_v1.cpp",
          "sha256": "3b5462ebefa4ed2e5bc1601fca2c34bf856f24a4a2d4b298b0f7e51f8b7ad47a"
        },
        {
          "bytes": 159,
          "git1": "acb8bd94feb82a0e4e9d70390398335e86f105b3",
          "git256": "67ccec1cde645b54dff0fd0adb8e24c20fd79ae3ad144df9f2fab09bba43d222",
          "kind": "header",
          "mode": "100644",
          "path": "research/common_cpu_block/block_codec_v1.hpp",
          "sha256": "867c0021e9a275fd12df1bc6df3d4f2a4cc9b84ea7076843aa610f92bbf7b218"
        },
        {
          "bytes": 113,
          "git1": "b7c54a93d7ea8a574c57f987b9d7645eace9b00c",
          "git256": "935b0a5659dd14e4a5f9ed48bbe313045fc3c1f07ba056462be02e69338f2de5",
          "kind": "header",
          "mode": "100644",
          "path": "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
          "sha256": "756d3a1d168019b2634c5deb3b9136cfcf6d4c2a270f4adee23a2f3653a9bd1c"
        },
        {
          "bytes": 271,
          "git1": "75be93a416a49842fc1d6122a4f45cb3cfbdec3a",
          "git256": "7a5359764d6abc854ccb6780dd04725a9eabf7056c84a2972b889eab1a10775c",
          "kind": "header",
          "mode": "100644",
          "path": "research/common_cpu_block/block_codec_v1_wire.hpp",
          "sha256": "64eb15cddd094c97daf22b4333aafbd9b3acfe027f5662c5e10273727ba5e5ba"
        },
        {
          "bytes": 323,
          "git1": "5d6322783866371f16b4ace656270d5bc942d686",
          "git256": "01539d37f459c352a11b35c729793dcc6783d2dae067fba989020d70e53584d3",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
          "sha256": "44d7daf6982ef8fa2ab2f014e707143545a4e53f060816ba6ed7b93f4d587760"
        },
        {
          "bytes": 322,
          "git1": "be02c23f03c32c14b4e7a2b97a09847ea8f81f7e",
          "git256": "6746a6dfde1e514aadf9b1098812313c1735258e7b5abc1b5f253ac807773ca9",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp",
          "sha256": "af553017964f3e03e85906c2d86a22ff62b54dc795e43c81cd7d2018ce36d9e7"
        },
        {
          "bytes": 301,
          "git1": "0aebaf7c934f27c2e4a0dad6be27b1c0889e3482",
          "git256": "d32246688a657d0cb09aa96b72e3719d7328d1bf0e6168624ffd424dc201bc3c",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
          "sha256": "54b66136e8dcf0998c4d2e5c1a3d80e09887a4e4e13cf6205a02cc10a61eb91e"
        },
        {
          "bytes": 416,
          "git1": "bbe4683c65da0446ab155675562ae78e155771b6",
          "git256": "bd31bcbda895c453e3fcbed82a544f5c0c05433857835e1a5a8e96c6cdd3014c",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
          "sha256": "1485841ab3ab7a754b9690863bb2ff2b73c1019cba3911eec09b08c6c28e4565"
        },
        {
          "bytes": 308,
          "git1": "1bdefed17e6414db31709ce4e81cecf3cedef0d7",
          "git256": "82c5470cc3acadba2e264b00fe4cbbb415f5a6a385376ef0aa0e4af53a9d44ee",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/context_rank_frame.hpp",
          "sha256": "d3654aebf76649599eae51767df067617fa1bb5aa07f280338360980383c6331"
        },
        {
          "bytes": 347,
          "git1": "5e6eb1a7213c273954acf74129028889db3c1d03",
          "git256": "b7d86392df6258eab2cd7c66919c4501ab6654b6e87598987df4ae55110699d1",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp",
          "sha256": "17e53d9bbc053e8d31f22e2e41a5db22c3355e5329bd2205383fd55b0fb06b4b"
        },
        {
          "bytes": 237,
          "git1": "d7af236a40ffe0b7d07dd7121d9a4a753617324b",
          "git256": "b42faa0ab78d4d609a50a71a9f3dcfd04319419f9e90c340169bc618bccf2ba1",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/context_rank_oracle.hpp",
          "sha256": "a275869d33e0f72e2f6544288c394bd424fb564055c90ac5889b14acb403110c"
        },
        {
          "bytes": 236,
          "git1": "8b10d3d76e303a88cbf02332473515cc1f94de35",
          "git256": "2e6452430e74f80d4d6b3561a5143559afdad7e97a54c8b0e176b8ee2f9f1fe0",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/context_rank_reference.hpp",
          "sha256": "6a25e6e9ddcca13ecdf437c78b367b91a637c7fb13a69ddb43e424012943ae7d"
        },
        {
          "bytes": 199,
          "git1": "72b6afcfa974eb72597c3322596434c6c000f00e",
          "git256": "64b753db246c03d4371f2c28b2b1285316b2449b67ec3f96e97423f43efe0b04",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
          "sha256": "8dc6d0321fcb62df2b750469ba4691b34c62beca65afccf7251c2fca22f66279"
        },
        {
          "bytes": 220,
          "git1": "df246d9a4945dcbcc12e91141a8e2f2bf3d9b11f",
          "git256": "54243458e5dcbe68ea505bbf76acdd4f35a0a2ffe7960f24fd98880e58c46211",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_jl_reference.hpp",
          "sha256": "a0f2e8f32de883af0839418c5b5976ef64914b47f6c93edf8206450ed359bcc7"
        },
        {
          "bytes": 206,
          "git1": "02c8c1ad8a2f3778a3899da583d8c445e76a2574",
          "git256": "abc96bc519ad64d6eb00ccd0de39cdfb4dc45c825b2d4a38fd5cd6be896b225f",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_jl_types.hpp",
          "sha256": "15b8af59125fa767be4a47605a1803a02ca416b222e85a556817a07a0d5436c9"
        },
        {
          "bytes": 365,
          "git1": "4e2d65cd680609111c8273a690a583e009f76cfc",
          "git256": "50085670c057d1764fa2d5194893c74edfabbb003904838d12ffa3f9cae5998d",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
          "sha256": "00e8c6680ff1d118729895e6aa017e7536e3093624e1dc244416f63423785331"
        },
        {
          "bytes": 391,
          "git1": "f310b4b17297c4106604696dfed7f2ff1ade4a27",
          "git256": "8b5f3b9872915a50dc5deb990e8a3e82ed758f6fa008786a5d5e4e5f5f8a86f5",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
          "sha256": "e35ffd507f36705cba402c52d433762a25741d2c09749410619fb7dd6acdfd58"
        },
        {
          "bytes": 370,
          "git1": "a315f1a643852fdef7b38593b2751c0f9b349da4",
          "git256": "4a5d37b07656e9a169946850f383d478d9303677fbb04fa3cd4d979bcd2fa727",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
          "sha256": "19735dd18d2c39e4710bc8bb6f4aaf00edd4684ebcca1a1b710c44b6075f7516"
        },
        {
          "bytes": 239,
          "git1": "2f99c23638c8ac5949316f1f311db7f6400893bf",
          "git256": "86469278717663a200497f9d38da8ded3c6d257ccbfc34a69ab726a2b848bfd2",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp",
          "sha256": "24c5ada4b4c2ae7eb8dd8c31e62648b7c2654fd45442682fa02fa0de4760bd82"
        },
        {
          "bytes": 337,
          "git1": "fe23fced57c4b73923b4103c4fe90252320a1ece",
          "git256": "da454600b682b7bab15e46a01315482454d26c9c43f00ecb24d7cd3a56a04eef",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp",
          "sha256": "bcffafbf547738aac1ce12d7ea0913d301670cd25411fb2dfa0e02e0a0db049e"
        },
        {
          "bytes": 315,
          "git1": "608fd443769b274a04f11cdde52888fddfb95c41",
          "git256": "2245368ccd3e75a5af53ab53903ba12815c35542b04016e0e3b0f2cf8dd9f4bc",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
          "sha256": "7e7b01d9bef20bf64ec27e1d4365e9d068b12e1ef9278e0a51bfa7a4d5cf3d2f"
        },
        {
          "bytes": 332,
          "git1": "5449e4f9707e52b88d9b1da5e5cc5235636bab04",
          "git256": "791b6941f143ad0c930897912d8219ee381a7ad78b1fcd467f50eeb730ba9e8c",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
          "sha256": "8cb6d7492e3444e9bc25543bf9bc08503c17efe54f6e2f4aa0868a8618861d70"
        },
        {
          "bytes": 382,
          "git1": "de5b6c95ed8eb01e1546c2c84b6dead55923ff8f",
          "git256": "888240f20b3b4833699fd5a4af60bb592bfcfae461c0c20502558cf030ff780a",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
          "sha256": "2dcf694d8dd70e4e203b0201523c8811114bed59e0b40fdd066fce61bb572fa1"
        },
        {
          "bytes": 297,
          "git1": "913da016a4dd2af67d113d5d78fd9ca3e69065c5",
          "git256": "7bc8821ed062611cdcdedd3f759999eeb5526c064fa23b2903b2d994cbd3bfee",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
          "sha256": "138f670153af1bfc9d70b5da8a9051af331795c82b2c6499cf31b47585001b08"
        },
        {
          "bytes": 373,
          "git1": "ce01c08cdae4c58933d800516f2df378c2b87392",
          "git256": "3ba7e68378f875e6573dcc1096fdf0b6be525be90df5b2d3bd2fa0f519a4e961",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
          "sha256": "f933634a80cf33bd4db9d10d0e23a717c1468cae30b7330f5016b3ec24f4e32f"
        },
        {
          "bytes": 338,
          "git1": "88ef54e7a5ab5dbb0e19185e5c963f959f15c883",
          "git256": "0ccb7c89adb2845559035c72a4e54caba99435eb6224dbcde8476c401a35246a",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
          "sha256": "934b341958cf4847c54ade998f9f0fdaba40687d0cba72abe4b426a9514991a2"
        },
        {
          "bytes": 363,
          "git1": "cbb59526aa3e2e36e1fe3b98819521a9638a2eda",
          "git256": "fac9a7214f1882394dc6baab99473b24949ccd3f9a43b31ce2c163a013854628",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
          "sha256": "36f3b2dcb3b6f56e429e1facead990bddb72f4272f8925ec09089b7c58b86412"
        },
        {
          "bytes": 205,
          "git1": "a52180be04e6753f1788a8b506b86fd56171b348",
          "git256": "8e0e06ef8cc9f4b195077915d24ba882d992017004162d69b3534cf9d6c4fb97",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_jt_oracle.hpp",
          "sha256": "cb556e66a87c7ae42470f2587203ee06ab582a8ab3f1b4d1275fbc4ee1c0c80e"
        },
        {
          "bytes": 211,
          "git1": "d1911e62be2ff62b20800ba625360e142c571632",
          "git256": "17cd610a31ff9e83596d026db2bba308b927427ba378526f4fc8bc5c93f2d571",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_jt_reference.hpp",
          "sha256": "4cea4055bee6f93cb5551d78fabd2624d551b17fe0aa32d8ef0f0991570e5bf5"
        },
        {
          "bytes": 206,
          "git1": "36a679549ee48c950d205118efc15d57cfd3718d",
          "git256": "6210e5e5b344ca4e8575e43b59d7f310e7925fd9ae1104d5c0bd04ec4ac28034",
          "kind": "header",
          "mode": "100644",
          "path": "research/decimal_lane/context_rank/cr_jt_types.hpp",
          "sha256": "7f99eac5ebed2fe1310e1a5f4100c73d2e8a4ed2ffeb6ec73231fc16c1761f8e"
        },
        {
          "bytes": 265,
          "git1": "274001b003f9d35732522db3831b8238bf3fb752",
          "git256": "425aa8f6f64964caa8288eb18109cb2267b513e2ecdf5b5315ffb063831f5c66",
          "kind": "header",
          "mode": "100644",
          "path": "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
          "sha256": "f4b9256e0a0c1b3bf6d9601780bb779de999cebe286f5db110dc77ccf2c58d27"
        },
        {
          "bytes": 216,
          "git1": "16e60a6c5039d9756b983c0ef3cb5cb3ffe7eaff",
          "git256": "31a5a977edf0657a63f705b1f5dd80f1917025541cf3b0ed838d98a8eb380607",
          "kind": "header",
          "mode": "100644",
          "path": "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
          "sha256": "e2834003134da3f6fb68751b968ed23cbbc6c03a5f36dbab5411db5dcfa0f96b"
        },
        {
          "bytes": 205,
          "git1": "43b456c14baaa2b144b597c74d1bb2f13a6a9c51",
          "git256": "a813f6625844313775f23f7f08a34b1963b7c7c000a8c355f2cdefcdbe261eed",
          "kind": "header",
          "mode": "100644",
          "path": "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
          "sha256": "f442eb2f00ee1869a18fb0790bb977b4844715202244b429cf591e7711d52c85"
        },
        {
          "bytes": 62,
          "git1": "d554bed60d02e947ba2e526b080caf77d4a0d99d",
          "git256": "07878d1daab7169c4c0388821b088bd48b981ac540a796dd8cc1125399d5ff8a",
          "kind": "development_tool",
          "mode": "100644",
          "path": "tools/ci/flitz_license_provenance.py",
          "sha256": "7471ab1e371447781a77bd8cf4a3b6bba3465baea646b8f56c74ec39909f7a3e"
        }
      ],
      "schema": "flitz-clean-shipping-source-profile/1",
      "shipping_payload": [],
      "stage": "SOURCE_DEVELOPMENT_ONLY",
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
      "tree": "2222222222222222222222222222222222222222"
    },
    "held": {
      ".gitattributes": "// invented fixture role .gitattributes\n",
      "LICENSE": "// invented fixture role LICENSE\n",
      "LICENSES/AGPL-3.0.txt": "// invented fixture role LICENSES/AGPL-3.0.txt\n",
      "LICENSES/Flitz-Noncommercial-1.0.txt": "// invented fixture role LICENSES/Flitz-Noncommercial-1.0.txt\n",
      "LICENSING.md": "// invented fixture role LICENSING.md\n",
      "RELEASE-DEPENDENCIES.md": "// invented fixture role RELEASE-DEPENDENCIES.md\n",
      "research/common_cpu_block/CMakeLists.txt": "// invented fixture role research/common_cpu_block/CMakeLists.txt\n",
      "research/common_cpu_block/block_codec_v1.cpp": "// invented fixture role """
    r"""research/common_cpu_block/block_codec_v1.cpp\n#include \"block_codec_v1_wire.hpp\"\n#include """
    r"""\"block_codec_v1_fast_nomatch.hpp\"\n#include \"cr_joint_schedule_frame.hpp\"\n#include """
    r"""\"cr_joint_schedule_frame_oracle.hpp\"\n#include \"cr_joint_literal_frame.hpp\"\n#include """
    r"""\"cr_joint_literal_frame_oracle.hpp\"\n#include \"cr_joint_tail_frame.hpp\"\n#include """
    r"""\"cr_joint_tail_frame_oracle.hpp\"\n#include \"cr_joint_residual_frame.hpp\"\n#include """
    r"""\"cr_joint_residual_frame_oracle.hpp\"\n#include <algorithm>\n#include <atomic>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <new>\n#include <optional>\n#include <utility>\n#include <variant>\n"""
    r"""#include <vector>\n",
      "research/common_cpu_block/block_codec_v1.hpp": "// invented fixture role """
    r"""research/common_cpu_block/block_codec_v1.hpp\n#include <array>\n#include <atomic>\n#include """
    r"""<cstddef>\n#include <cstdint>\n#include <span>\n",
      "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": "// invented fixture role """
    r"""research/common_cpu_block/block_codec_v1_fast_nomatch.hpp\n#include \"block_codec_v1.hpp\"\n",
      "research/common_cpu_block/block_codec_v1_wire.hpp": "// invented fixture role """
    r"""research/common_cpu_block/block_codec_v1_wire.hpp\n#include \"block_codec_v1.hpp\"\n#include """
    r"""\"owned_v2_sha256.hpp\"\n#include \"owned_wire_primitives.hpp\"\n#include <algorithm>\n#include """
    r"""<array>\n#include <functional>\n#include <memory>\n#include <optional>\n",
      "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": "// invented fixture role """
    r"""research/decimal_lane/adaptive_context/adaptive_context_frame.hpp\n#include """
    r"""\"adaptive_context_reference.hpp\"\n#include \"phrase_dependency_profile.hpp\"\n#include """
    r"""<algorithm>\n#include <array>\n#include <cstddef>\n#include <cstdint>\n#include <optional>\n#include """
    r"""<span>\n#include <utility>\n#include <vector>\n",
      "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp\n#include """
    r"""\"adaptive_context_reference.hpp\"\n#include <algorithm>\n#include <array>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <memory>\n#include <optional>\n#include <span>\n#include <stdexcept>\n"""
    r"""#include <utility>\n#include <vector>\n",
      "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": "// invented fixture role """
    r"""research/decimal_lane/adaptive_context/adaptive_context_reference.hpp\n#include <algorithm>\n"""
    r"""#include <array>\n#include <cstddef>\n#include <cstdint>\n#include <limits>\n#include <memory>\n"""
    r"""#include <optional>\n#include <span>\n#include <stdexcept>\n#include <utility>\n#include <vector>\n",
      "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": "// invented fixture role """
    r"""research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp\n#if """
    r"""defined(FLITZ_RAM_CLEAN_PHRASE_PROFILE)\n#if FLITZ_RAM_CLEAN_PHRASE_PROFILE != 1\n#error """
    r"""\"fixture\"\n#endif\n#include \"../../private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp"""
    r"""\"\n#include \"../../private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp\"\n#else\n#include """
    r"""\"self_phrase_lanes_reference.hpp\"\n#endif\n",
      "research/decimal_lane/context_rank/context_rank_frame.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/context_rank_frame.hpp\n#include \"adaptive_context_frame.hpp\"\n"""
    r"""#include \"context_rank_reference.hpp\"\n#include <algorithm>\n#include <array>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <optional>\n#include <span>\n#include <utility>\n#include <vector>\n",
      "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/context_rank_frame_oracle.hpp\n#include """
    r"""\"context_rank_frame.hpp\"\n#include \"context_rank_oracle.hpp\"\n#include """
    r"""\"adaptive_context_oracle.hpp\"\n#include <algorithm>\n#include <array>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <optional>\n#include <span>\n#include <utility>\n#include <vector>\n",
      "research/decimal_lane/context_rank/context_rank_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/context_rank_oracle.hpp\n#include \"context_rank_reference.hpp\"\n"""
    r"""#include <algorithm>\n#include <array>\n#include <cstddef>\n#include <cstdint>\n#include """
    r"""<stdexcept>\n#include <vector>\n",
      "research/decimal_lane/context_rank/context_rank_reference.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/context_rank_reference.hpp\n#include <algorithm>\n#include """
    r"""<array>\n#include <cstddef>\n#include <cstdint>\n#include <limits>\n#include <span>\n#include """
    r"""<stdexcept>\n#include <vector>\n",
      "research/decimal_lane/context_rank/cr_jl_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_jl_oracle.hpp\n#include \"cr_jl_types.hpp\"\n#include """
    r"""<algorithm>\n#include <functional>\n#include <memory>\n#include <new>\n#include <utility>\n",
      "research/decimal_lane/context_rank/cr_jl_reference.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_jl_reference.hpp\n#include \"cr_jl_types.hpp\"\n#include """
    r"""<algorithm>\n#include <functional>\n#include <limits>\n#include <memory>\n#include <new>\n#include <utility>\n",
      "research/decimal_lane/context_rank/cr_jl_types.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_jl_types.hpp\n#include <array>\n#include <cstddef>\n#include """
    r"""<cstdint>\n#include <optional>\n#include <span>\n#include <stdexcept>\n#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_literal_frame.hpp\n#include """
    r"""\"cr_joint_schedule_frame.hpp\"\n#include \"cr_jl_reference.hpp\"\n#include <algorithm>\n#include """
    r"""<array>\n#include <atomic>\n#include <cstddef>\n#include <cstdint>\n#include <memory>\n#include """
    r"""<optional>\n#include <span>\n#include <type_traits>\n#include <utility>\n#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp\n#include """
    r"""\"cr_joint_literal_frame.hpp\"\n#include \"cr_joint_schedule_frame_oracle.hpp\"\n#include """
    r"""\"cr_jl_oracle.hpp\"\n#include <algorithm>\n#include <array>\n#include <atomic>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <memory>\n#include <optional>\n#include <span>\n#include <utility>\n"""
    r"""#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_residual_frame.hpp\n#include """
    r"""\"cr_joint_residual_reference.hpp\"\n#include \"cr_joint_tail_frame.hpp\"\n#include <algorithm>\n"""
    r"""#include <array>\n#include <atomic>\n#include <cstddef>\n#include <cstdint>\n#include <new>\n"""
    r"""#include <optional>\n#include <span>\n#include <stdexcept>\n#include <utility>\n#include <variant>\n",
      "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp\n#include """
    r"""\"cr_joint_residual_frame.hpp\"\n#include \"cr_joint_residual_oracle.hpp\"\n#include """
    r"""\"cr_joint_tail_frame_oracle.hpp\"\n#include <string_view>\n",
      "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp\n#include """
    r"""\"cr_joint_residual_reference.hpp\"\n#include \"cr_joint_schedule_oracle.hpp\"\n#include """
    r"""<algorithm>\n#include <array>\n#include <atomic>\n#include <cstddef>\n#include <cstdint>\n#include """
    r"""<memory>\n#include <span>\n#include <utility>\n#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_residual_reference.hpp\n#include """
    r"""\"cr_joint_schedule_reference.hpp\"\n#include <algorithm>\n#include <array>\n#include <atomic>\n"""
    r"""#include <bit>\n#include <cstddef>\n#include <cstdint>\n#include <memory>\n#include <span>\n#include """
    r"""<utility>\n#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp\n#include \"context_rank_frame.hpp\"\n"""
    r"""#include \"cr_joint_schedule_reference.hpp\"\n#include <algorithm>\n#include <array>\n#include """
    r"""<atomic>\n#include <cstddef>\n#include <cstdint>\n#include <optional>\n#include <span>\n#include """
    r"""<utility>\n#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp\n#include """
    r"""\"cr_joint_schedule_frame.hpp\"\n#include \"cr_joint_schedule_oracle.hpp\"\n#include """
    r"""\"context_rank_frame_oracle.hpp\"\n#include <algorithm>\n#include <array>\n#include <atomic>\n"""
    r"""#include <cstddef>\n#include <cstdint>\n#include <optional>\n#include <span>\n#include <utility>\n"""
    r"""#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp\n#include """
    r"""\"cr_joint_schedule_reference.hpp\"\n#include <algorithm>\n#include <array>\n#include <atomic>\n"""
    r"""#include <cstddef>\n#include <cstdint>\n#include <memory>\n#include <span>\n#include <utility>\n"""
    r"""#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp\n#include """
    r"""\"../adaptive_context/adaptive_context_reference.hpp\"\n#include <algorithm>\n#include <array>\n"""
    r"""#include <atomic>\n#include <bit>\n#include <cstddef>\n#include <cstdint>\n#include <limits>\n"""
    r"""#include <memory>\n#include <span>\n#include <stdexcept>\n#include <utility>\n#include <vector>\n",
      "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_tail_frame.hpp\n#include \"cr_joint_literal_frame.hpp\"\n"""
    r"""#include \"cr_jt_reference.hpp\"\n#include <algorithm>\n#include <array>\n#include <atomic>\n"""
    r"""#include <cstddef>\n#include <cstdint>\n#include <new>\n#include <optional>\n#include <span>\n"""
    r"""#include <stdexcept>\n#include <utility>\n",
      "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp\n#include """
    r"""\"cr_joint_tail_frame.hpp\"\n#include \"cr_joint_literal_frame_oracle.hpp\"\n#include """
    r"""\"cr_jt_oracle.hpp\"\n#include <algorithm>\n#include <array>\n#include <atomic>\n#include <cstddef>\n"""
    r"""#include <cstdint>\n#include <new>\n#include <optional>\n#include <span>\n#include <utility>\n",
      "research/decimal_lane/context_rank/cr_jt_oracle.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_jt_oracle.hpp\n#include \"cr_jt_types.hpp\"\n#include """
    r"""\"cr_jl_oracle.hpp\"\n#include <algorithm>\n#include <memory>\n#include <new>\n#include <utility>\n",
      "research/decimal_lane/context_rank/cr_jt_reference.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_jt_reference.hpp\n#include \"cr_jt_types.hpp\"\n#include """
    r"""\"cr_jl_reference.hpp\"\n#include <algorithm>\n#include <memory>\n#include <new>\n#include <utility>\n",
      "research/decimal_lane/context_rank/cr_jt_types.hpp": "// invented fixture role """
    r"""research/decimal_lane/context_rank/cr_jt_types.hpp\n#include <array>\n#include <cstddef>\n#include """
    r"""<cstdint>\n#include <optional>\n#include <span>\n#include <stdexcept>\n#include <vector>\n",
      "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": "// invented fixture """
    r"""role research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp\n#include <algorithm>\n"""
    r"""#include <array>\n#include <cstddef>\n#include <cstdint>\n#include <limits>\n#include <span>\n"""
    r"""#include <stdexcept>\n#include <utility>\n#include <vector>\n",
      "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": "// invented fixture role """
    r"""research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp\n#include <algorithm>\n#include """
    r"""<array>\n#include <bit>\n#include <cstddef>\n#include <cstdint>\n#include <optional>\n#include <span>\n",
      "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": "// invented fixture role """
    r"""research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp\n#include <array>\n#include """
    r"""<cstddef>\n#include <cstdint>\n#include <span>\n#include <stdexcept>\n#include <vector>\n",
      "tools/ci/flitz_license_provenance.py": "// invented fixture role tools/ci/flitz_license_provenance.py\n"
    },
    "sha": "ae045fe92ff9ae5497394327ef33d8ded45e77b9f3bf226d8e9aa4f8d2fb433f"
  }
}"""
)


def enc(value):
    return (json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False) + "\n").encode(
        "ascii"
    )


def strong(raw):
    return hashlib.sha256(raw).hexdigest()


def pin(raw):
    return [len(raw), strong(raw)]


def source_pin(raw):
    blob = b"blob " + str(len(raw)).encode() + b"\0" + raw
    return dict(
        bytes=len(raw),
        sha256=strong(raw),
        git1=hashlib.sha1(blob, usedforsecurity=False).hexdigest(),
        git256=strong(blob),
    )


def fixture(product):
    v = copy.deepcopy(FIXTURES[product])
    p = v["profile"]
    held = {k: b.encode("ascii") for k, b in v["held"].items()}
    assert strong(enc(p)) == v["sha"]
    return p, held


def build(p):
    rows = []
    held = {}
    tool = b"invented compiler metadata; not executable"
    held["tool:invented-compiler"] = tool
    for target in p["targets"]:
        tid = target["id"]
        obj = ("invented object:" + tid).encode()
        deps = enc({"invented": target["source_deps"]})
        held["object:" + tid] = obj
        held["dep:" + tid] = deps
        rows.append(
            {
                "target": tid,
                "tu": target["tu"],
                "dependencies": target["source_deps"],
                "defines": target["defines"],
                "options": target["options"],
                "tool": "invented-compiler",
                "object": pin(obj),
                "dep_report": pin(deps),
            }
        )
    c = {
        "schema": "flitz-clean-compile-relation/1",
        "profile": strong(enc(p)),
        "tools": [{"id": "invented-compiler", "class": "BUILD_ONLY", "evidence": pin(tool)}],
        "rows": rows,
    }
    return c, held


def linked(p, c):
    held = {}
    objects = {row["target"]: row["object"] for row in c["rows"]}
    ids = sorted({x for t in p["targets"] for x in t["system_links"]})
    sdk = {}
    for sid in ids:
        body = ("invented SDK import relation:" + sid).encode()
        held["sdk:" + sid] = body
        sdk[sid] = pin(body)
    artifacts = {}
    for target in p["targets"]:
        tid = target["id"]
        body = ("invented linked output:" + tid).encode()
        held["artifact:" + tid] = body
        artifacts[tid] = pin(body)
    rows = []
    for target in p["targets"]:
        tid = target["id"]
        report = ("invented native receipt:" + tid).encode()
        held["native:" + tid] = report
        inputs = ["OBJECT:" + tid + ":" + objects[tid][1]]
        inputs += ["TARGET:" + t + ":" + artifacts[t][1] for t in target["links"]]
        inputs += ["SDK_IMPORT:" + x + ":" + sdk[x][1] for x in target["system_links"]]
        rows.append(
            {
                "target": tid,
                "inputs": inputs,
                "normal_imports": [x.lower() + ".dll" for x in target["system_links"]],
                "delay_imports": [],
                "artifact": artifacts[tid],
                "native_report": pin(report),
            }
        )
    link = {
        "schema": "flitz-clean-link-relation/1",
        "profile": strong(enc(p)),
        "compile": strong(enc(c)),
        "rows": rows,
        "runtime_members": [],
        "tool_shipped": [],
        "sdk_bindings": [{"id": s, "class": "SDK_IMPORT_BINDING", "evidence": sdk[s]} for s in ids],
    }
    return link, held


def notice(p, link):
    body = b"invented notice text, no legal grant"
    t = sorted("TARGET:" + x["id"] for x in p["targets"])
    sdk = sorted({"SDK_IMPORT:" + s for x in p["targets"] for s in x["system_links"]})
    plan = {
        "schema": "flitz-clean-notice-plan/2",
        "profile": strong(enc(p)),
        "link": strong(enc(link)),
        "components": sorted(t + sdk),
        "sdk_notice_status": [{"component": key, "status": "SDK_IMPORT_BINDING_ONLY_UNASSESSED"} for key in sdk],
        "required": [{"path": "notices/invented.txt", "components": t, "pin": pin(body)}],
        "rights": dict.fromkeys(("title", "retail_terms", "runtime", "fees", "signing", "store"), "UNASSESSED"),
    }
    observed = {
        "schema": "flitz-clean-notice-relation/1",
        "plan": strong(enc(plan)),
        "rows": [{"path": "notices/invented.txt", "pin": pin(body)}],
    }
    return plan, observed, {"notices/invented.txt": body}


class ShippingClosureControls(unittest.TestCase):
    def assert_hold(self, reason, action, *args):
        with self.assertRaises(gate.Hold) as held:
            action(*args)
        self.assertEqual(str(held.exception), reason)

    def state(self, row, expected):
        self.assertEqual(row["state"], expected)
        self.assertEqual(row["release"], "HOLD")
        self.assertEqual(row["title"], "UNASSESSED")
        self.assertFalse(row["package"] or row["sign"] or row["submit"])

    def source(self, p, source):
        data = enc(p)
        return gate.observe_source(data, strong(data), source)

    def chain(self, product="FlitzFS"):
        p, source = fixture(product)
        c, ch = build(p)
        link, lh = linked(p, c)
        return p, source, c, ch, link, lh

    @staticmethod
    def args(p, source, c=None, ch=None, link=None, lh=None):
        out = [enc(p), strong(enc(p)), source]
        if c is not None:
            out += [enc(c), strong(enc(c)), ch]
        if link is not None:
            out += [enc(link), strong(enc(link)), lh]
        return out

    def test_three_source_relations(self):
        for product in FIXTURES:
            with self.subTest(product=product):
                p, source = fixture(product)
                self.state(self.source(p, source), "SOURCE_RELATION_ONLY")
                if product == "FlitzRAM":
                    historical = dict(p, format="sha256", head="1" * 64, tree="2" * 64)
                    self.assert_hold("PROFILE_CONTEXT", self.source, historical, source)

    def test_raw_document_boundaries(self):
        p, source = fixture("FlitzZip")
        raw = enc(p)
        self.assert_hold("DOCUMENT_PIN", gate.observe_source, raw, "a" * 64, source)
        duplicate = raw.replace(b'{"external_rights":', b'{"external_rights":null,"external_rights":', 1)
        # The canonical root begins with "external_rights".
        self.assertNotEqual(duplicate, raw)
        self.assert_hold("JSON_DUPLICATE", gate.observe_source, duplicate, strong(duplicate), source)
        spaced = raw.replace(b":", b": ", 1)
        self.assert_hold("JSON_CANONICAL", gate.observe_source, spaced, strong(spaced), source)
        deep = b"[" * 21 + b"0" + b"]" * 21
        self.assert_hold("JSON_DEPTH", gate.observe_source, deep, strong(deep), source)

        class NoRead(bytes):
            def __len__(self):
                raise AssertionError("non-builtin raw was touched")

        self.assert_hold("DOCUMENT_BYTES", gate.observe_source, NoRead(raw), strong(raw), source)
        self.assert_hold("HELD_ROSTER", self.source, p, type("NoDict", (dict,), {})(source))
        changed = dict(source)
        first = next(iter(changed))
        changed[first] = NoRead(changed[first])
        self.assert_hold("BODY_BYTES", self.source, p, changed)

    def test_source_roster_and_pins(self):
        p, source = fixture("FlitzZip")
        first = next(iter(source))
        missing = dict(source)
        missing.pop(first)
        self.assert_hold("HELD_ROSTER", self.source, p, missing)
        extra = dict(source)
        extra["third_party/unreviewed.hpp"] = b"not admitted"
        self.assert_hold("HELD_ROSTER", self.source, p, extra)
        changed = dict(source)
        changed[first] = b"x" + changed[first][1:]
        self.assert_hold("BODY_PIN", self.source, p, changed)
        q = copy.deepcopy(p)
        q["roles"][0]["git1"] = "a" * 40
        self.assert_hold("BODY_PIN", self.source, q, source)
        q = copy.deepcopy(p)
        q["roles"][0]["path"] = "../LICENSE"
        self.assert_hold("SOURCE_ROSTER", self.source, q, source)
        q = copy.deepcopy(p)
        historic = next(x for x in q["roles"] if x["kind"] == "legacy_governance")
        historic["kind"] = "tu"
        self.assert_hold("ROLE_CLASS", self.source, q, source)
        q = copy.deepcopy(p)
        q["targets"][0]["cmake"] = "CMakeLists.txt"
        self.assert_hold("TARGET_GRAPH", self.source, q, source)
        q = copy.deepcopy(p)
        q["shipping_payload"] = ["bin/FlitzZip.exe"]
        self.assert_hold("NO_SHIPPING_TARGET", self.source, q, source)

    def test_include_and_clean_macro(self):
        p, source = fixture("FlitzRAM")
        q = copy.deepcopy(p)
        q["targets"][0]["defines"] = []
        self.assert_hold("TARGET_GRAPH", self.source, q, source)
        q = copy.deepcopy(p)
        q["includes"]["research/common_cpu_block/block_codec_v1.hpp"]["angles"].append("unknown")
        self.assert_hold("INCLUDE_GRAPH", self.source, q, source)
        changed = dict(source)
        q = copy.deepcopy(p)
        path = "research/common_cpu_block/block_codec_v1.hpp"
        changed[path] += b'#include "outside.hpp"\n'
        row = next(r for r in q["roles"] if r["path"] == path)
        row.update(source_pin(changed[path]))
        self.assert_hold("INCLUDE_LITERAL", self.source, q, changed)
        changed = dict(source)
        q = copy.deepcopy(p)
        path = "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp"
        changed[path] = changed[path].replace(b"#if defined", b"#if !defined", 1)
        row = next(r for r in q["roles"] if r["path"] == path)
        row.update(source_pin(changed[path]))
        self.assert_hold("INACTIVE_LEGACY", self.source, q, changed)

    def test_three_compile_link_relations(self):
        for product in FIXTURES:
            with self.subTest(product=product):
                p, source, c, ch, link, lh = self.chain(product)
                self.state(gate.observe_compile(*self.args(p, source, c, ch)), "COMPILE_RELATION_ONLY")
                self.state(gate.observe_link(*self.args(p, source, c, ch, link, lh)), "LINK_RELATION_ONLY")

    def test_compile_refusals(self):
        p, source, c, ch, _, _ = self.chain("FlitzRAM")
        for field, value, reason in (
            ("defines", [], "COMPILE_PROFILE"),
            ("defines", ["FLITZ_RAM_CLEAN_PHRASE_PROFILE=0"], "COMPILE_PROFILE"),
            ("options", [], "COMPILE_PROFILE"),
            ("dependencies", c["rows"][0]["dependencies"] + ["third_party/old.hpp"], "COMPILE_DEPENDENCIES"),
            ("tool", "unknown", "COMPILE_TOOL"),
            ("tu", "tests/unrelated.cpp", "COMPILE_ROSTER"),
        ):
            q = copy.deepcopy(c)
            q["rows"][0][field] = value
            self.assert_hold(reason, gate.observe_compile, *self.args(p, source, q, ch))
        q = copy.deepcopy(c)
        q["rows"] = []
        self.assert_hold("COMPILE_ROSTER", gate.observe_compile, *self.args(p, source, q, ch))
        q = copy.deepcopy(c)
        q["tools"][0]["class"] = "PAYLOAD"
        self.assert_hold("TOOL_CLASS", gate.observe_compile, *self.args(p, source, q, ch))
        q = dict(ch)
        q.pop(next(k for k in q if k.startswith("object:")))
        self.assert_hold("HELD_ROSTER", gate.observe_compile, *self.args(p, source, c, q))
        q = dict(ch)
        k = next(k for k in q if k.startswith("dep:"))
        q[k] = b"x" + q[k][1:]
        self.assert_hold("BODY_PIN", gate.observe_compile, *self.args(p, source, c, q))

    def test_link_refusals(self):
        p, source, c, ch, link, lh = self.chain()
        q = copy.deepcopy(link)
        q["rows"][1]["inputs"].append("TOOL:invented-compiler")
        self.assert_hold("TOOL_SHIPPED", gate.observe_link, *self.args(p, source, c, ch, q, lh))
        q = copy.deepcopy(link)
        q["rows"][1]["inputs"][1] = "TARGET:flitzfs_clean_core:" + "a" * 64
        self.assert_hold("LINK_INPUTS", gate.observe_link, *self.args(p, source, c, ch, q, lh))
        q = copy.deepcopy(link)
        q["runtime_members"] = ["unreviewed-crt-member"]
        self.assert_hold("RUNTIME_UNREVIEWED", gate.observe_link, *self.args(p, source, c, ch, q, lh))
        q = copy.deepcopy(link)
        q["rows"][1]["normal_imports"].append("mystery.dll")
        self.assert_hold("LINK_IMPORT_SCOPE", gate.observe_link, *self.args(p, source, c, ch, q, lh))
        q = copy.deepcopy(link)
        q["rows"][1]["delay_imports"] = ["mystery.dll"]
        self.assert_hold("LINK_IMPORT_SCOPE", gate.observe_link, *self.args(p, source, c, ch, q, lh))
        q = copy.deepcopy(link)
        q["sdk_bindings"].pop()
        self.assert_hold("SDK_ROSTER", gate.observe_link, *self.args(p, source, c, ch, q, lh))
        q = dict(lh)
        k = next(k for k in q if k.startswith("native:"))
        q[k] = b"x" + q[k][1:]
        self.assert_hold("BODY_PIN", gate.observe_link, *self.args(p, source, c, ch, link, q))

    def test_artifact_exclusion(self):
        p, source, c, ch, link, lh = self.chain("FlitzZip")
        args = self.args(p, source, c, ch, link, lh)
        a = {
            "schema": "flitz-clean-artifact-relation/1",
            "profile": strong(enc(p)),
            "link": strong(enc(link)),
            "payload": [],
        }
        self.state(gate.observe_artifact(*args, enc(a), strong(enc(a)), {}), "EMPTY_PAYLOAD_RELATION_ONLY")
        for path, kind, reason in (
            ("tools/format.exe", "PRODUCT", "PAYLOAD_FORBIDDEN"),
            ("bin/tests/fixture.exe", "PRODUCT", "PAYLOAD_FORBIDDEN"),
            ("third_party/vendor.dll", "PRODUCT", "PAYLOAD_FORBIDDEN"),
            ("licenses/AGPL-3.0.txt", "NOTICE", "PAYLOAD_FORBIDDEN"),
            ("bin/FlitzZip.exe", "PRODUCT", "NO_SHIPPING_TARGET"),
        ):
            q = copy.deepcopy(a)
            q["payload"] = [{"path": path, "kind": kind, "pin": pin(b"invented")}]
            self.assert_hold(reason, gate.observe_artifact, *args, enc(q), strong(enc(q)), {})

    def test_notice_relation_and_refusals(self):
        for product in ("FlitzZip", "FlitzRAM"):
            p, source, c, ch, link, lh = self.chain(product)
            args = self.args(p, source, c, ch, link, lh)
            plan, got, held = notice(p, link)
            pr, ob = enc(plan), enc(got)
            actual = gate.observe_notice(*args, pr, strong(pr), ob, strong(ob), held)
            self.state(actual, "NOTICE_RELATION_ONLY")
            self.assertEqual(actual["sdk_notice_status"], [])
            q = copy.deepcopy(plan)
            q["sdk_notice_status"] = [{"component": "SDK_IMPORT:Unknown", "status": "APPROVED"}]
            self.assert_hold(
                "SDK_NOTICE_STATUS", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held
            )
        p, source, c, ch, link, lh = self.chain("FlitzFS")
        args = self.args(p, source, c, ch, link, lh)
        plan, got, held = notice(p, link)
        pr = enc(plan)
        ob = enc(got)
        actual = gate.observe_notice(*args, pr, strong(pr), ob, strong(ob), held)
        self.state(actual, "NOTICE_RELATION_ONLY")
        expected = [
            {"component": "SDK_IMPORT:Advapi32", "status": "SDK_IMPORT_BINDING_ONLY_UNASSESSED"},
            {"component": "SDK_IMPORT:Kernel32", "status": "SDK_IMPORT_BINDING_ONLY_UNASSESSED"},
        ]
        self.assertEqual(actual["sdk_notice_status"], expected)
        for status in (
            [],
            expected[:1],
            expected[::-1],
            expected + [{"component": "SDK_IMPORT:Unknown", "status": "APPROVED"}],
            [{"component": expected[0]["component"], "status": "APPROVED"}, expected[1]],
        ):
            q = copy.deepcopy(plan)
            q["sdk_notice_status"] = status
            self.assert_hold(
                "SDK_NOTICE_STATUS", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held
            )
        q = copy.deepcopy(plan)
        q["schema"] = "flitz-clean-notice-plan/1"
        self.assert_hold("NOTICE_CONTEXT", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held)
        q = copy.deepcopy(plan)
        q.pop("sdk_notice_status")
        self.assert_hold("NOTICE_PLAN", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held)
        q = copy.deepcopy(got)
        q["rows"] = []
        self.assert_hold("NOTICE_ROSTER", gate.observe_notice, *args, pr, strong(pr), enc(q), strong(enc(q)), held)
        q = copy.deepcopy(got)
        q["rows"].append(copy.deepcopy(q["rows"][0]))
        self.assert_hold("NOTICE_ROSTER", gate.observe_notice, *args, pr, strong(pr), enc(q), strong(enc(q)), held)
        q = dict(held)
        k = next(iter(q))
        q[k] = b"x" + q[k][1:]
        self.assert_hold("BODY_PIN", gate.observe_notice, *args, pr, strong(pr), ob, strong(ob), q)
        q = copy.deepcopy(plan)
        q["required"] = []
        self.assert_hold("NOTICE_OMISSION", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held)
        q = copy.deepcopy(plan)
        q["components"].append("TOOL:invented-compiler")
        self.assert_hold("NOTICE_COMPONENTS", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held)
        q = copy.deepcopy(plan)
        q["required"][0]["path"] = "notices/AGPL-3.0.txt"
        self.assert_hold("NOTICE_PATH", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held)
        q = copy.deepcopy(plan)
        q["rights"]["title"] = "APPROVED"
        self.assert_hold("RIGHTS_UNASSESSED", gate.observe_notice, *args, enc(q), strong(enc(q)), ob, strong(ob), held)


if __name__ == "__main__":
    unittest.main()
