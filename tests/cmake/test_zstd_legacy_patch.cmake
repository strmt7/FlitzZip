# Purpose: Verify reproducible dependency patching, idempotence and fail-closed
# source/write boundaries using isolated copies of the provenance archive.
# Inputs: REPO_ROOT and BINARY_DIR identify this checkout and its build tree.
# Outputs: Fails on a missing/incorrect transformation or unexpected overwrite;
# retains small generated fixtures in the build tree for diagnosis.
if(NOT DEFINED REPO_ROOT)
  message(FATAL_ERROR "REPO_ROOT is required")
endif()
if(DEFINED CVE_CACHE_MODULE_DIR OR DEFINED CVE_CACHE_SOURCE_DIR)
  if(NOT DEFINED CVE_CACHE_MODULE_DIR OR NOT DEFINED CVE_CACHE_SOURCE_DIR)
    message(FATAL_ERROR "Incomplete private CVE cache fixture")
  endif()
  include("${CVE_CACHE_MODULE_DIR}/PatchZstdLegacy.cmake")
  flitzzip_patch_zstd_literals("${CVE_CACHE_SOURCE_DIR}")
  return()
endif()
include("${REPO_ROOT}/cmake/PatchZstdLegacy.cmake")
if(DEFINED COMPONENT_SOURCE_FILE)
  include("${REPO_ROOT}/cmake/ZstdHeaderComponents.cmake")
  file(READ "${COMPONENT_SOURCE_FILE}" component_content)
  flitzzip_publish_zstd_header_component(
    "${COMPONENT_OUTPUT_FILE}" "${COMPONENT_EXPECTED}" "${component_content}")
  return()
endif()
if(DEFINED PATCH_SOURCE_DIR)
  flitzzip_patch_zstd_legacy("${PATCH_SOURCE_DIR}")
  return()
endif()
if(NOT DEFINED BINARY_DIR)
  message(FATAL_ERROR "BINARY_DIR is required")
endif()

set(ARCHIVE "${REPO_ROOT}/third_party/upstream/zstd/v1.5.7/zstd-v1.5.7.zip")
file(SHA256 "${ARCHIVE}" archive_before)
if(NOT archive_before STREQUAL
   "7897bc5d620580d9b7cd3539c44b59d78f3657d33663fe97a145e07b4ebd69a4")
  message(FATAL_ERROR "Dependency-patch fixture archive identity mismatch")
endif()
string(
  RANDOM
  LENGTH 16
  ALPHABET 0123456789abcdef nonce)
set(SCRATCH "${BINARY_DIR}/tests/zstd-legacy-patch-${nonce}")
if(EXISTS "${SCRATCH}")
  message(FATAL_ERROR "Refusing a preexisting dependency-patch fixture")
endif()
file(MAKE_DIRECTORY "${SCRATCH}")

# Retired generators remain accessible through their exact published Git tree.
# They construct passive migration inputs only; production uses the current
# direct canonical generator and never builds these historical implementations.
find_program(GIT_EXECUTABLE NAMES git REQUIRED)
set(HISTORICAL_COMMIT "06d52f0b21614c74b718b0a7b249e2aec54a0c8b")
set(HISTORICAL_ROOT "${SCRATCH}/historical")
set(HISTORICAL_ARCHIVE "${SCRATCH}/historical-cmake.tar")
execute_process(
  COMMAND "${GIT_EXECUTABLE}" archive --format=tar
          "--output=${HISTORICAL_ARCHIVE}" "${HISTORICAL_COMMIT}" cmake
  WORKING_DIRECTORY "${REPO_ROOT}"
  RESULT_VARIABLE historical_result
  ERROR_VARIABLE historical_error
  TIMEOUT 20)
if(NOT historical_result EQUAL 0)
  message(FATAL_ERROR "Exact historical migration source is unavailable; "
                      "use a full Git checkout: ${historical_error}")
endif()
file(MAKE_DIRECTORY "${HISTORICAL_ROOT}")
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E tar xf "${HISTORICAL_ARCHIVE}"
  WORKING_DIRECTORY "${HISTORICAL_ROOT}"
  RESULT_VARIABLE historical_extraction
  TIMEOUT 20)
if(NOT historical_extraction EQUAL 0)
  message(FATAL_ERROR "Historical migration source extraction failed")
endif()

# Purpose: Prepare one exact historical decoder generation boundary. Inputs: A
# private fixture and a fixed stage from the pinned published Git tree. Outputs:
# Verified passive source bytes; child function definitions cannot replace
# current production functions.
function(prepare_historical_decoder_stage root stage)
  execute_process(
    COMMAND
      "${CMAKE_COMMAND}" "-DHISTORICAL_ROOT=${HISTORICAL_ROOT}"
      "-DFIXTURE_ROOT=${root}" "-DSTAGE=${stage}" -P
      "${REPO_ROOT}/tests/cmake/prepare_historical_zstd.cmake"
    RESULT_VARIABLE result
    ERROR_VARIABLE error
    TIMEOUT 30)
  if(NOT result EQUAL 0)
    message(
      FATAL_ERROR "Historical migration fixture preparation failed: ${error}")
  endif()
endfunction()

# Extract the provenance archive once; mutations use separate ordinary copies
# and cannot modify this template or one another.
set(TEMPLATE_ROOT "${SCRATCH}/upstream")
file(MAKE_DIRECTORY "${TEMPLATE_ROOT}")
execute_process(
  COMMAND
    "${CMAKE_COMMAND}" -E tar xf "${ARCHIVE}" --
    "zstd-1.5.7/lib/legacy/zstd_v05.c" "zstd-1.5.7/lib/legacy/zstd_legacy.h"
    "zstd-1.5.7/lib/common/allocations.h" "zstd-1.5.7/lib/dictBuilder/cover.h"
    "zstd-1.5.7/lib/common/zstd_internal.h"
    "zstd-1.5.7/lib/compress/hist.h" "zstd-1.5.7/lib/legacy/zstd_v04.c"
    "zstd-1.5.7/lib/compress/zstdmt_compress.c"
    "zstd-1.5.7/lib/dictBuilder/cover.c"
    "zstd-1.5.7/lib/dictBuilder/fastcover.c"
    "zstd-1.5.7/lib/dictBuilder/zdict.c"
    "zstd-1.5.7/lib/common/entropy_common.c" "zstd-1.5.7/lib/common/huf.h"
    "zstd-1.5.7/lib/common/zstd_common.c"
    "zstd-1.5.7/lib/common/xxhash.h" "zstd-1.5.7/lib/compress/fse_compress.c"
    "zstd-1.5.7/lib/common/fse.h"
    "zstd-1.5.7/lib/compress/zstd_compress_sequences.c"
    "zstd-1.5.7/lib/compress/huf_compress.c"
    "zstd-1.5.7/lib/compress/zstd_compress.c"
    "zstd-1.5.7/lib/compress/zstd_lazy.c"
    "zstd-1.5.7/lib/compress/zstd_compress_internal.h"
    "zstd-1.5.7/lib/compress/zstd_opt.c"
    "zstd-1.5.7/lib/decompress/huf_decompress.c"
    "zstd-1.5.7/lib/decompress/zstd_decompress_block.c"
    "zstd-1.5.7/lib/decompress/zstd_decompress.c"
    "zstd-1.5.7/lib/dictBuilder/divsufsort.c" "zstd-1.5.7/lib/legacy/zstd_v01.c"
    "zstd-1.5.7/lib/legacy/zstd_v06.c" "zstd-1.5.7/lib/legacy/zstd_v02.c"
    "zstd-1.5.7/lib/legacy/zstd_v03.c" "zstd-1.5.7/lib/legacy/zstd_v07.c"
    "zstd-1.5.7/lib/zdict.h" "zstd-1.5.7/lib/zstd.h"
  WORKING_DIRECTORY "${TEMPLATE_ROOT}"
  RESULT_VARIABLE extraction_result
  TIMEOUT 20)
if(NOT extraction_result EQUAL 0)
  message(FATAL_ERROR "Dependency-patch fixture extraction failed")
endif()

file(
  GLOB_RECURSE TEMPLATE_FILES
  RELATIVE "${TEMPLATE_ROOT}"
  "${TEMPLATE_ROOT}/*")
foreach(template_file IN LISTS TEMPLATE_FILES)
  string(MAKE_C_IDENTIFIER "${template_file}" template_key)
  file(SHA256 "${TEMPLATE_ROOT}/${template_file}" "template_${template_key}")
endforeach()

# Purpose: Copy the pinned patched-input template into a fresh fixture. Inputs:
# name identifies a test-owned directory below scratch. Outputs: Returns that
# fixture's source root through output; no binaries.
function(prepare_fixture name output)
  set(root "${SCRATCH}/${name}")
  if(EXISTS "${root}")
    message(FATAL_ERROR "Refusing a preexisting dependency-patch fixture")
  endif()
  file(MAKE_DIRECTORY "${root}")
  file(COPY "${TEMPLATE_ROOT}/zstd-1.5.7" DESTINATION "${root}")
  set(${output}
      "${root}/zstd-1.5.7"
      PARENT_SCOPE)
endfunction()

# Purpose: Isolate a component publisher's failure without repeating unrelated
# decoder transformations. Inputs: Unique name within this test's scratch.
# Outputs: Returns a new component-only fixture with no upstream source copies.
function(prepare_component_fixture name output)
  set(root "${SCRATCH}/${name}")
  if(EXISTS "${root}")
    message(FATAL_ERROR "Refusing a preexisting component fixture")
  endif()
  file(MAKE_DIRECTORY "${root}/lib/common")
  set(${output}
      "${root}"
      PARENT_SCOPE)
endfunction()

# Purpose: Require a child patch to reject one invalid fixture without
# overwrite. Inputs: root owns the fixture; cause is the exact expected failure
# diagnostic; optional third argument selects the relative source boundary;
# optional fourth selects a canonical component for publisher tests. Outputs:
# Fails if the child succeeds, rejects for another reason, or changes the
# selected source.
function(require_rejection root cause)
  if(ARGC GREATER 2)
    set(relative "${ARGV2}")
  else()
    set(relative "lib/legacy/zstd_v05.c")
  endif()
  set(source "${root}/${relative}")
  file(SHA256 "${source}" before)
  set(component_arguments)
  if(ARGC GREATER 3)
    file(SHA256 "${ARGV3}" component_expected)
    string(REGEX REPLACE "\\.flitzzip-component(\\.raw)?$" "" component_output
                         "${source}")
    list(APPEND component_arguments "-DCOMPONENT_SOURCE_FILE=${ARGV3}"
         "-DCOMPONENT_OUTPUT_FILE=${component_output}"
         "-DCOMPONENT_EXPECTED=${component_expected}")
  endif()
  execute_process(
    COMMAND
      "${CMAKE_COMMAND}" "-DREPO_ROOT=${REPO_ROOT}" "-DPATCH_SOURCE_DIR=${root}"
      ${component_arguments} -P "${CMAKE_CURRENT_LIST_FILE}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
    TIMEOUT 30)
  if(result EQUAL 0 OR NOT "${output}${error}" MATCHES "${cause}")
    message(
      FATAL_ERROR "Invalid fixture was not rejected as expected: ${error}")
  endif()
  file(SHA256 "${source}" after)
  if(NOT before STREQUAL after)
    message(FATAL_ERROR "Rejected dependency patch changed source")
  endif()
endfunction()

prepare_fixture(previous previous)
set(_previous_source "${previous}/lib/legacy/zstd_v05.c")
file(READ "${_previous_source}" previous_content)
string(
  CONCAT previous_contract
         "/* Purpose: Construct a fully owned buffered decoder, never a "
         "partial context.\n"
         " * Inputs: None; allocator failure is a normal error path.\n"
         " * Outputs: Returns a complete owner or NULL after releasing "
         "partial allocations. */\n")
string(REPLACE "ZBUFFv05_DCtx* ZBUFFv05_createDCtx(void)\n"
               "${previous_contract}ZBUFFv05_DCtx* ZBUFFv05_createDCtx(void)\n"
               previous_content "${previous_content}")
string(CONCAT previous_create "    zbc->zc = ZSTDv05_createDCtx();\n"
              "    if (zbc->zc==NULL) {\n        free(zbc);\n"
              "        return NULL;\n    }\n")
string(REPLACE "    zbc->zc = ZSTDv05_createDCtx();\n" "${previous_create}"
               previous_content "${previous_content}")
file(WRITE "${_previous_source}.fixture" "${previous_content}")
configure_file("${_previous_source}.fixture" "${_previous_source}" @ONLY
               NEWLINE_STYLE LF)
file(SHA256 "${_previous_source}" previous_hash)
if(NOT previous_hash STREQUAL
   "ee643222919c3a354da6f71d69f55c681ae0647a274384f2143afbe63dd5d9be")
  message(FATAL_ERROR "Earlier constructor-repair fixture identity mismatch")
endif()
flitzzip_patch_zstd_legacy("${previous}")

prepare_fixture(fresh fresh)
# Ordinary caller variables must not change component selection in CMake's
# dynamically scoped functions. These names previously made bare comparisons
# resolve to unrelated caller text instead of the intended literal labels.
foreach(component_name IN ITEMS owner sequence literals continue block one_shot)
  set(${component_name} "unrelated caller value")
endforeach()
flitzzip_patch_zstd_legacy("${fresh}")
include("${REPO_ROOT}/tests/cmake/test_zstd_product_identity.cmake")
check_zstd_product_identity("${fresh}" "${SCRATCH}")
foreach(component_name IN ITEMS owner sequence literals continue block one_shot)
  unset(${component_name})
endforeach()
include("${REPO_ROOT}/tests/cmake/test_zstd_probe_outputs.cmake")
check_zstd_probe_outputs("${fresh}/lib" "${SCRATCH}")

# Reconstruct the exact pre-CVE generated modern decoder from the immutable
# upstream source and the inverse of the four reviewed literal-fragment edits.
# The historical generated block must converge on the same full new identity.
prepare_fixture(previous-modern-cve previous_modern_cve)
set(_modern_block
    "${previous_modern_cve}/lib/decompress/zstd_decompress_block.c")
file(READ "${_modern_block}" old_block)
string(FIND "${old_block}" "/*! ZSTD_decodeLiteralsBlock() :" old_begin)
string(FIND "${old_block}" "/* Hidden declaration for fullbench */" old_end)
if(old_begin LESS 0 OR old_end LESS_EQUAL old_begin)
  message(FATAL_ERROR "Previous modern literal-decoder boundary changed")
endif()
file(READ "${REPO_ROOT}/cmake/ZstdLiteralsDecoder.c" previous_fragment)
string(FIND "${previous_fragment}" "/* CVE-2026-124851: upstream " helper_begin)
string(FIND "${previous_fragment}" "typedef struct {\n    size_t lhSize;"
            helper_end)
if(helper_begin LESS 0 OR helper_end LESS_EQUAL helper_begin)
  message(FATAL_ERROR "Previous modern literal helper boundary changed")
endif()
string(SUBSTRING "${previous_fragment}" 0 ${helper_begin} fragment_prefix)
string(SUBSTRING "${previous_fragment}" ${helper_end} -1 fragment_suffix)
string(CONCAT previous_fragment "${fragment_prefix}" "${fragment_suffix}")
string(
  REPLACE "\n        ZSTD_zeroLiteralsBufferPadding(dctx, header.litSize);\n"
               "\n" previous_fragment "${previous_fragment}")
string(REPLACE "\n    ZSTD_zeroLiteralsBufferPadding(dctx, header.litSize);\n"
               "\n" previous_fragment "${previous_fragment}")
string(SHA256 prior_fragment_hash "${previous_fragment}")
if(NOT prior_fragment_hash STREQUAL
   "b167886a70638a50b8961df9fa00da8b9f6b20a6a99c431dd350d1801d8d98c3")
  message(FATAL_ERROR "Previous modern literal fragment identity mismatch")
endif()
string(SUBSTRING "${old_block}" 0 ${old_begin} block_prefix)
string(SUBSTRING "${old_block}" ${old_end} -1 block_suffix)
string(CONCAT previous_block "${block_prefix}" "${previous_fragment}" "\n"
              "${block_suffix}")
string(SHA256 prior_block_hash "${previous_block}")
if(NOT prior_block_hash STREQUAL
   "9bfbc4cd0e92c2f51c5caefc62adb07d538371f166858dcdaf99c2a10d145490")
  message(FATAL_ERROR "Previous modern generated decoder identity mismatch")
endif()
file(WRITE "${_modern_block}.fixture" "${previous_block}")
configure_file("${_modern_block}.fixture" "${_modern_block}" @ONLY
               NEWLINE_STYLE LF)
file(SHA256 "${_modern_block}" prior_written)
if(NOT prior_written STREQUAL prior_block_hash)
  message(FATAL_ERROR "Previous modern decoder fixture write mismatch")
endif()
flitzzip_patch_zstd_literals("${previous_modern_cve}")
file(SHA256 "${_modern_block}" fixed_block_hash)
file(SHA256 "${fresh}/lib/decompress/zstd_decompress_block.c" fresh_block_hash)
if(NOT fixed_block_hash STREQUAL
   "28efa165c91f86132b205dd93da74dd72b72ae4783d45b4d19ccd967419dfc65"
   OR NOT fresh_block_hash STREQUAL fixed_block_hash)
  message(FATAL_ERROR
          "Previous modern CVE correction differs from fresh source")
endif()
flitzzip_patch_zstd_literals("${previous_modern_cve}")
file(SHA256 "${_modern_block}" repeated_block_hash)
if(NOT repeated_block_hash STREQUAL fixed_block_hash)
  message(FATAL_ERROR "Modern CVE correction was not idempotent")
endif()

# A selected generated cache must not authorize stale recipe fragments.
# Private module copies allow negative controls without editing the checkout.
set(_cve_modules "${SCRATCH}/modern-cve-cache-modules")
file(MAKE_DIRECTORY "${_cve_modules}")
foreach(role IN ITEMS PatchZstdLegacy.cmake ZstdLiteralsDecoder.c
                     ZstdContinuityWindow.c)
  configure_file("${REPO_ROOT}/cmake/${role}" "${_cve_modules}/${role}"
                 COPYONLY)
endforeach()
# Purpose: Check a private cache fixture without mutating generated source.
# Inputs: Expected success or exact fragment-identity refusal.
# Outputs: Requires the complete generated source to retain its identity.
function(check_cve_cache expected_success)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DREPO_ROOT=${REPO_ROOT}"
            "-DCVE_CACHE_MODULE_DIR=${_cve_modules}"
            "-DCVE_CACHE_SOURCE_DIR=${previous_modern_cve}"
            -P "${CMAKE_CURRENT_LIST_FILE}"
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 20)
  if(expected_success)
    if(NOT result EQUAL 0)
      message(FATAL_ERROR "Exact modern CVE cache reuse failed: ${out}${err}")
    endif()
  elseif(result EQUAL 0 OR NOT "${out}${err}" MATCHES
                               "Zstandard CVE fragment identity mismatch")
    message(FATAL_ERROR "Changed modern CVE recipe was not rejected")
  endif()
  file(SHA256 "${_modern_block}" after_cache)
  if(NOT after_cache STREQUAL fixed_block_hash)
    message(FATAL_ERROR "Modern CVE cache source changed during fixture")
  endif()
endfunction()
check_cve_cache(TRUE)
foreach(role IN ITEMS ZstdLiteralsDecoder.c ZstdContinuityWindow.c)
  file(APPEND "${_cve_modules}/${role}" "\n/* private unadmitted fixture */\n")
  check_cve_cache(FALSE)
  configure_file("${REPO_ROOT}/cmake/${role}" "${_cve_modules}/${role}"
                 COPYONLY)
  file(REMOVE "${_cve_modules}/${role}")
  check_cve_cache(FALSE)
  configure_file("${REPO_ROOT}/cmake/${role}" "${_cve_modules}/${role}"
                 COPYONLY)
endforeach()
check_cve_cache(TRUE)

prepare_fixture(previous-literals previous_literals)
prepare_historical_decoder_stage("${previous_literals}" "literals")
flitzzip_patch_zstd_legacy("${previous_literals}")

prepare_fixture(previous-bufferless previous_bufferless)
flitzzip_patch_zstd_foundation("${previous_bufferless}")
file(SHA256 "${previous_bufferless}/lib/decompress/zstd_decompress.c"
     previous_bufferless_hash)
if(NOT previous_bufferless_hash STREQUAL
   "8ef204750636b93311fe4f0e6e2db66990e399ae78fc837dcf5c6c4c0d636354")
  message(FATAL_ERROR "Previous bufferless fixture identity mismatch")
endif()
flitzzip_patch_zstd_legacy("${previous_bufferless}")

# Purpose: Reconstruct exact historical stream bytes to test migration from both
# preceding revisions. Inputs: root owns a freshly patched fixture and
# keep_probes selects the historical read-only probe revision. Outputs:
# Publishes only hash-verified historical bytes below root; no decoder copy.
function(prepare_previous_stream root keep_probes)
  include("${REPO_ROOT}/cmake/ZstdLegacyStream.cmake")
  foreach(version IN ITEMS v05 v06 v07)
    set(stream_key "_zstd_legacy_stream_${version}")
    set(stream_source "${root}/lib/legacy/zstd_${version}.c")
    file(READ "${stream_source}" stream_content)
    string(FIND "${stream_content}"
                "\n\n/* Purpose: Measure a public legacy byte cursor"
                distance_begin)
    string(FIND "${stream_content}" "\n\n/* Purpose: Acquire stream buffers"
                distance_end)
    if(distance_begin LESS 0 OR distance_end LESS_EQUAL distance_begin)
      message(FATAL_ERROR "Previous empty stream fixture boundary mismatch")
    endif()
    string(SUBSTRING "${stream_content}" 0 ${distance_begin} prefix)
    string(SUBSTRING "${stream_content}" ${distance_end} -1 suffix)
    string(CONCAT stream_content "${prefix}" "${suffix}")
    foreach(pointer IN ITEMS "iend, *ip" "oend, *op" "iend, ip" "ip, istart"
                             "op, ostart")
      string(REPLACE ", " " - " difference "${pointer}")
      string(REPLACE "*ip" "(*ip)" difference "${difference}")
      string(REPLACE "*op" "(*op)" difference "${difference}")
      string(REPLACE "ZBUFF${version}_cursorDistance(${pointer})"
                     "${difference}" stream_content "${stream_content}")
    endforeach()
    string(REPLACE "*srcSizePtr != 0 ? istart + *srcSizePtr : istart"
                   "istart + *srcSizePtr" stream_content "${stream_content}")
    foreach(capacity IN ITEMS maxDstSizePtr dstCapacityPtr)
      string(REPLACE "*${capacity} != 0 ? ostart + *${capacity} : ostart"
                     "ostart + *${capacity}" stream_content "${stream_content}")
    endforeach()
    foreach(pair IN ITEMS "loadedSize" "flushedSize")
      string(REPLACE "if (${pair} != 0)\n        " "" stream_content
                     "${stream_content}")
    endforeach()
    string(REPLACE "if (headerSize != 0)\n                    " ""
                   stream_content "${stream_content}")
    string(REPLACE "if (*srcSizePtr != 0)\n                        " ""
                   stream_content "${stream_content}")
    if(keep_probes)
      set(expected "${${stream_key}_empty_prior}")
    else()
      string(FIND "${stream_content}" "\n\n#ifdef SUPERZIP_ZSTD_BUFFER_PROBES"
                  hook_begin)
      string(FIND "${stream_content}" "${${stream_key}_end}" hook_end)
      if(hook_begin LESS 0 OR hook_end LESS_EQUAL hook_begin)
        message(FATAL_ERROR "Previous stream fixture boundary mismatch")
      endif()
      string(SUBSTRING "${stream_content}" 0 ${hook_begin} stream_prefix)
      string(SUBSTRING "${stream_content}" ${hook_end} -1 stream_suffix)
      string(CONCAT stream_content "${stream_prefix}" "${stream_suffix}")
      set(expected "${${stream_key}_prior}")
    endif()
    string(SHA256 stream_previous_hash "${stream_content}")
    if(NOT stream_previous_hash STREQUAL expected)
      message(FATAL_ERROR "Previous stream fixture identity mismatch")
    endif()
    file(WRITE "${stream_source}.fixture" "${stream_content}")
    configure_file("${stream_source}.fixture" "${stream_source}" @ONLY
                   NEWLINE_STYLE LF)
  endforeach()
endfunction()

prepare_fixture(previous-stream previous_stream)
prepare_historical_decoder_stage("${previous_stream}" "stream")
prepare_previous_stream("${previous_stream}" FALSE)
flitzzip_patch_zstd_legacy("${previous_stream}")

prepare_fixture(previous-empty-stream previous_empty_stream)
prepare_historical_decoder_stage("${previous_empty_stream}" "stream")
prepare_previous_stream("${previous_empty_stream}" TRUE)
flitzzip_patch_zstd_legacy("${previous_empty_stream}")

# Migrate the exact last stream revision before explicit history extents.
prepare_fixture(previous-history previous_history)
prepare_historical_decoder_stage("${previous_history}" "stream")
include("${REPO_ROOT}/cmake/ZstdLegacyHistory.cmake")
foreach(version IN ITEMS v05 v06 v07)
  set(_history_key "_zstd_legacy_history_${version}")
  file(SHA256 "${previous_history}/lib/legacy/zstd_${version}.c" history_hash)
  if(NOT history_hash STREQUAL "${${_history_key}_original}")
    message(FATAL_ERROR "Previous legacy history fixture identity mismatch")
  endif()
endforeach()
flitzzip_patch_zstd_legacy("${previous_history}")

# Migrate the exact history rewrite before dictionary error propagation.
prepare_fixture(previous-dictionary previous_dictionary)
prepare_historical_decoder_stage("${previous_dictionary}" "history")
include("${REPO_ROOT}/cmake/ZstdLegacyDictionary.cmake")
foreach(version IN ITEMS v05 v06 v07)
  set(_dictionary_key "_zstd_legacy_dictionary_${version}")
  file(SHA256 "${previous_dictionary}/lib/legacy/zstd_${version}.c"
       dictionary_hash)
  if(NOT dictionary_hash STREQUAL "${${_dictionary_key}_original}")
    message(FATAL_ERROR "Previous legacy dictionary fixture identity mismatch")
  endif()
endforeach()
flitzzip_patch_zstd_legacy("${previous_dictionary}")

# Migrate the exact previously published canonical decoder cache into
# independent history ownership. This fixture is reconstructed from immutable
# provenance; no unsafe historical implementation is copied into a tracked
# source fixture.
prepare_fixture(previous-decoder-owner previous_decoder_owner)
include("${REPO_ROOT}/cmake/ZstdLegacyOwnedDecoderHashes.cmake")
prepare_historical_decoder_stage("${previous_decoder_owner}" "preowner")
foreach(version IN ITEMS v05 v06 v07)
  set(_owner_key "_zstd_owned_decoder_${version}")
  file(SHA256 "${previous_decoder_owner}/lib/legacy/zstd_${version}.c"
       decoder_owner_hash)
  if(NOT decoder_owner_hash STREQUAL "${${_owner_key}_original}")
    message(
      FATAL_ERROR
        "Previous canonical decoder ownership fixture identity mismatch")
  endif()
endforeach()
flitzzip_patch_zstd_legacy("${previous_decoder_owner}")

# Migrate the fully owned canonical sources published before generator
# consolidation.
prepare_fixture(previous-canonical previous_canonical)
prepare_historical_decoder_stage("${previous_canonical}" "complete")
foreach(version IN ITEMS v05 v06 v07)
  file(SHA256 "${previous_canonical}/lib/legacy/zstd_${version}.c"
       canonical_hash)
  if(NOT canonical_hash STREQUAL "${_zstd_owned_decoder_${version}_patched}")
    message(FATAL_ERROR "Historical canonical fixture identity mismatch")
  endif()
endforeach()
flitzzip_patch_zstd_legacy("${previous_canonical}")

# Independently recreate each exact preceding canonical block parser from
# the newly generated private copy, then require full migration and identity.
prepare_fixture(previous-block-limit previous_block_limit)
flitzzip_patch_zstd_legacy("${previous_block_limit}")
set(version_constants BLOCKSIZE ZSTDv06_BLOCKSIZE_MAX
                      ZSTDv07_BLOCKSIZE_ABSOLUTEMAX)
set(previous_hashes
    "1acf1966ee63e81576c91eb915269e043cfe1fdfae98fa506fddb3e106b3eac6"
    "dfaa535a3034a9703d5253db67cb24b0b88add6a92e427862b2a0eb38a9e25ee"
    "703b0cba069d4500cdd7477f4698efbb9f8a14d3629d1a069ccbc7d9329b9628")
set(current_hashes
    "04071b65c6a7f6de3b0196bf10438b673cc2e7138f2e810a49a40dab3cf93b60"
    "38497950d1579e9da76de0e952ae143d78f9b8f302a6dfbce59bddf9f02d89ed"
    "29ed6cc74e8c6413dcd693bf402a4f732613e1134bfc3905906f306b8100f5a8")
set(versions v05 v06 v07)
foreach(version limit old_hash new_hash IN ZIP_LISTS versions version_constants
    previous_hashes current_hashes)
  set(source "${previous_block_limit}/lib/legacy/zstd_${version}.c")
  file(SHA256 "${source}" actual)
  if(NOT actual STREQUAL new_hash)
    message(FATAL_ERROR "Legacy block-limit generated identity mismatch")
  endif()
  file(READ "${source}" content)
  set(guard "    if (cSize > ${limit}) return ERROR(corruption_detected);\n")
  string(REPLACE "${guard}" "" previous_content "${content}")
  string(SHA256 actual "${previous_content}")
  if(NOT actual STREQUAL old_hash)
    message(FATAL_ERROR "Legacy block-limit previous fixture identity mismatch")
  endif()
  file(WRITE "${source}.fixture" "${previous_content}")
  configure_file("${source}.fixture" "${source}" @ONLY NEWLINE_STYLE LF)
  file(SHA256 "${source}" actual)
  if(NOT actual STREQUAL old_hash)
    message(FATAL_ERROR "Legacy block-limit previous write identity mismatch")
  endif()
endforeach()
flitzzip_patch_zstd_legacy("${previous_block_limit}")

prepare_fixture(previous-allocator previous_allocator)
flitzzip_patch_zstd_legacy("${previous_allocator}")
set(_previous_allocator_source "${previous_allocator}/lib/common/allocations.h")
file(READ "${_previous_allocator_source}" allocator_content)
set(_allocator_guard
    "#ifndef ZSTD_ALLOCATIONS_H\n#define ZSTD_ALLOCATIONS_H\n\n")
string(REPLACE "${_allocator_guard}" "" allocator_content
               "${allocator_content}")
string(REPLACE "/* custom memory allocation functions */"
               "${_allocator_guard}/* custom memory allocation functions */"
               allocator_content "${allocator_content}")
string(SHA256 allocator_previous_hash "${allocator_content}")
if(NOT allocator_previous_hash STREQUAL
   "b1e3a6f3460a0558727860cd0ade078c2311cc474c6a4aafc161bdf938c296cd")
  message(FATAL_ERROR "Previous allocator fixture identity mismatch")
endif()
file(WRITE "${_previous_allocator_source}.fixture" "${allocator_content}")
configure_file("${_previous_allocator_source}.fixture"
               "${_previous_allocator_source}" @ONLY NEWLINE_STYLE LF)
flitzzip_patch_zstd_legacy("${previous_allocator}")

# Recreate the exact preceding COVER cleanup revision independently of the new
# migration branch, then require migration to match a fresh provenance repair.
prepare_fixture(previous-cover previous_cover)
set(_previous_cover_source "${previous_cover}/lib/dictBuilder/cover.c")
file(READ "${_previous_cover_source}" original_cover)
string(FIND "${original_cover}" "COVER_dictSelection_t COVER_selectDict("
            original_begin)
string(FIND "${original_cover}" "/**\n * Parameters for COVER_tryParameters()."
            original_end)
math(EXPR original_length "${original_end} - ${original_begin}")
string(SUBSTRING "${original_cover}" ${original_begin} ${original_length}
                 original_selection)
file(READ "${REPO_ROOT}/cmake/ZstdCoverSelection.c" repaired_selection)
# Build the exact preceding full repair directly from the immutable fixture;
# later evaluation changes must not alter this historical migration control.
flitzzip_patch_zstd_base("${previous_cover}")
file(READ "${_previous_cover_source}" repaired_cover)
string(REPLACE "${repaired_selection}\n" "${original_selection}"
               previous_cover_content "${repaired_cover}")
string(
  CONCAT
    current_cover_call
    "const COVER_dictContent_t content = {dict, dictBufferCapacity, tail};\n"
    "    selection = COVER_selectDict(content, dictBufferCapacity,")
string(CONCAT previous_cover_call
              "selection = COVER_selectDict(dict + tail, dictBufferCapacity, "
              "dictBufferCapacity - tail,")
string(REPLACE "${current_cover_call}" "${previous_cover_call}"
               previous_cover_content "${previous_cover_content}")
string(REPLACE "COVER_freeSelectedDictionary(selection.dictContent);"
               "free(selection.dictContent);" previous_cover_content
               "${previous_cover_content}")
file(WRITE "${_previous_cover_source}.fixture" "${previous_cover_content}")
configure_file("${_previous_cover_source}.fixture" "${_previous_cover_source}"
               @ONLY NEWLINE_STYLE LF)
file(SHA256 "${_previous_cover_source}" previous_cover_hash)
if(NOT previous_cover_hash STREQUAL
   "89a86e4217d306fd236bfb41cbdb7081e13082d88acc0f780a713df46da3b0da")
  message(FATAL_ERROR "Earlier COVER cleanup fixture identity mismatch")
endif()
flitzzip_patch_zstd_legacy("${previous_cover}")
file(SHA256 "${_previous_cover_source}" migrated_cover_hash)
file(SHA256 "${fresh}/lib/dictBuilder/cover.c" fresh_cover_hash)
if(NOT migrated_cover_hash STREQUAL fresh_cover_hash)
  message(FATAL_ERROR "COVER cleanup migration differs from fresh repair")
endif()
set(COMPONENT_BOUNDARIES
    "lib/zstd_public.h"
    "lib/zstd_static.h"
    "lib/zdict_public.h"
    "lib/zdict_static.h"
    "lib/common/fse_public.h"
    "lib/common/fse_static.h"
    "lib/common/xxhash_public.h"
    "lib/common/xxhash_static.h"
    "lib/common/xxhash_implementation.h")
set(BOUNDARIES
    ${COMPONENT_BOUNDARIES}
    "lib/common/zstd_common.c"
    "lib/zstd.h"
    "lib/common/fse.h"
    "lib/compress/zstd_compress_sequences.c"
    "lib/legacy/zstd_v05.c"
    "lib/legacy/zstd_legacy.h"
    "lib/common/allocations.h"
    "lib/dictBuilder/cover.h"
    "lib/compress/hist.h"
    "lib/legacy/zstd_v04.c"
    "lib/compress/zstdmt_compress.c"
    "lib/dictBuilder/cover.c"
    "lib/dictBuilder/fastcover.c"
    "lib/dictBuilder/zdict.c"
    "lib/common/entropy_common.c"
    "lib/common/huf.h"
    "lib/common/xxhash.h"
    "lib/compress/fse_compress.c"
    "lib/compress/zstd_compress.c"
    "lib/compress/huf_compress.c"
    "lib/compress/zstd_lazy.c"
    "lib/compress/zstd_compress_internal.h"
    "lib/compress/zstd_opt.c"
    "lib/decompress/huf_decompress.c"
    "lib/decompress/zstd_decompress_block.c"
    "lib/decompress/zstd_decompress.c"
    "lib/dictBuilder/divsufsort.c"
    "lib/legacy/zstd_v01.c"
    "lib/legacy/zstd_v02.c"
    "lib/legacy/zstd_v03.c"
    "lib/legacy/zstd_v06.c"
    "lib/legacy/zstd_v07.c"
    "lib/zdict.h")
prepare_fixture(prior_comments prior_comments)
flitzzip_patch_zstd_foundation("${prior_comments}")
include("${REPO_ROOT}/cmake/ZstdCommentClarifications.cmake")
math(EXPR last_comment_file "${_zstd_comment_file_count} - 1")
foreach(comment_file RANGE 0 ${last_comment_file} 1)
  set(_comment_key "_zstd_comment_${comment_file}")
  set(_comment_source "${prior_comments}/${${_comment_key}_path}")
  file(READ "${_comment_source}" content)
  math(EXPR last_comment "${${_comment_key}_count} - 1")
  foreach(comment_index RANGE 0 ${last_comment} 1)
    if(comment_index GREATER_EQUAL "${${_comment_key}_prior_count}")
      string(REPLACE "${${_comment_key}_${comment_index}_new}"
                     "${${_comment_key}_${comment_index}_old}" content
                     "${content}")
    endif()
  endforeach()
  string(SHA256 prior_hash "${content}")
  if(NOT prior_hash STREQUAL "${${_comment_key}_prior}")
    message(FATAL_ERROR "Previous comment fixture identity mismatch")
  endif()
  file(WRITE "${_comment_source}.fixture" "${content}")
  configure_file("${_comment_source}.fixture" "${_comment_source}" @ONLY
                 NEWLINE_STYLE LF)
  file(SHA256 "${_comment_source}" written_prior_hash)
  if(NOT written_prior_hash STREQUAL "${${_comment_key}_prior}")
    message(FATAL_ERROR "Previous comment fixture write identity mismatch")
  endif()
endforeach()
flitzzip_patch_zstd_legacy("${prior_comments}")
foreach(boundary IN LISTS BOUNDARIES)
  string(MAKE_C_IDENTIFIER "${boundary}" key)
  file(SHA256 "${fresh}/${boundary}" "before_${key}")
  file(SHA256 "${previous}/${boundary}" migrated)
  if(NOT "${before_${key}}" STREQUAL migrated)
    message(
      FATAL_ERROR "Incremental patch differs from fresh source: ${boundary}")
  endif()
  file(SHA256 "${previous_literals}/${boundary}" migrated_literals)
  if(NOT "${before_${key}}" STREQUAL migrated_literals)
    message(
      FATAL_ERROR "Previous literal-decoder migration differs from fresh source"
    )
  endif()
  file(SHA256 "${previous_bufferless}/${boundary}" migrated_bufferless)
  if(NOT "${before_${key}}" STREQUAL migrated_bufferless)
    message(
      FATAL_ERROR "Previous bufferless migration differs from fresh source")
  endif()
  file(SHA256 "${previous_allocator}/${boundary}" migrated_allocator)
  if(NOT "${before_${key}}" STREQUAL migrated_allocator)
    message(
      FATAL_ERROR "Previous allocator migration differs from fresh source")
  endif()
  file(SHA256 "${previous_stream}/${boundary}" migrated_stream)
  if(NOT "${before_${key}}" STREQUAL migrated_stream)
    message(FATAL_ERROR "Previous stream migration differs from fresh source")
  endif()
  file(SHA256 "${previous_empty_stream}/${boundary}" migrated_empty_stream)
  if(NOT "${before_${key}}" STREQUAL migrated_empty_stream)
    message(
      FATAL_ERROR "Previous empty stream migration differs from fresh source")
  endif()
  file(SHA256 "${previous_history}/${boundary}" migrated_history)
  if(NOT "${before_${key}}" STREQUAL migrated_history)
    message(
      FATAL_ERROR "Previous legacy history migration differs from fresh source")
  endif()
  file(SHA256 "${previous_dictionary}/${boundary}" migrated_dictionary)
  if(NOT "${before_${key}}" STREQUAL migrated_dictionary)
    message(
      FATAL_ERROR "Previous dictionary migration differs from fresh source")
  endif()
  file(SHA256 "${previous_decoder_owner}/${boundary}" migrated_decoder_owner)
  if(NOT "${before_${key}}" STREQUAL migrated_decoder_owner)
    message(
      FATAL_ERROR "Previous canonical decoder ownership migration differs "
                  "from fresh source")
  endif()
  file(SHA256 "${previous_canonical}/${boundary}" migrated_canonical)
  if(NOT "${before_${key}}" STREQUAL migrated_canonical)
    message(
      FATAL_ERROR "Historical canonical migration differs from fresh source")
  endif()
  file(SHA256 "${previous_block_limit}/${boundary}" migrated_block_limit)
  if(NOT "${before_${key}}" STREQUAL migrated_block_limit)
    message(FATAL_ERROR "Legacy block-limit migration differs from fresh source")
  endif()
  file(SHA256 "${prior_comments}/${boundary}" migrated_comments)
  if(NOT "${before_${key}}" STREQUAL migrated_comments)
    message(FATAL_ERROR "Previous comment migration differs from fresh source")
  endif()
endforeach()
flitzzip_patch_zstd_legacy("${fresh}")
foreach(boundary IN LISTS BOUNDARIES)
  string(MAKE_C_IDENTIFIER "${boundary}" key)
  file(SHA256 "${fresh}/${boundary}" repeated)
  if(NOT "${before_${key}}" STREQUAL repeated)
    message(FATAL_ERROR "Dependency patch is not idempotent: ${boundary}")
  endif()
  if(boundary IN_LIST COMPONENT_BOUNDARIES)
    continue()
  endif()
  prepare_fixture("drift-${key}" drift)
  file(APPEND "${drift}/${boundary}" "\n/* fixture source drift */\n")
  require_rejection("${drift}" "Zstandard patch source identity mismatch"
                    "${boundary}")
  foreach(phase IN ITEMS input output)
    string(MAKE_C_IDENTIFIER "${boundary}" boundary_name)
    prepare_fixture("interrupted-${boundary_name}-${phase}" interrupted)
    set(PARTIAL "${interrupted}/${boundary}.flitzzip-patch")
    if(phase STREQUAL "input")
      string(APPEND PARTIAL ".raw")
    endif()
    file(WRITE "${PARTIAL}" "fixture-owned incomplete patch\n")
    file(SHA256 "${PARTIAL}" partial_before)
    require_rejection("${interrupted}"
                      "Incomplete or concurrent Zstandard patch" "${boundary}")
    file(SHA256 "${PARTIAL}" partial_after)
    if(NOT partial_before STREQUAL partial_after)
      message(FATAL_ERROR "Dependency patch overwrote an incomplete patch")
    endif()
  endforeach()
endforeach()

foreach(component IN LISTS COMPONENT_BOUNDARIES)
  # Missing and altered generated components must reject an already published
  # graph. Monitor the dispatcher during absence, then the altered component.
  file(RENAME "${fresh}/${component}" "${fresh}/${component}.missing")
  require_rejection("${fresh}" "Missing Zstandard header component"
                    "lib/zstd.h")
  file(RENAME "${fresh}/${component}.missing" "${fresh}/${component}")
  file(READ "${fresh}/${component}" original_component)
  file(APPEND "${fresh}/${component}" "\n/* fixture component drift */\n")
  require_rejection("${fresh}" "Zstandard header component identity mismatch"
                    "${component}")
  file(WRITE "${fresh}/${component}.fixture" "${original_component}")
  configure_file("${fresh}/${component}.fixture" "${fresh}/${component}" @ONLY
                 NEWLINE_STYLE LF)
  file(SHA256 "${fresh}/${component}" restored)
  string(MAKE_C_IDENTIFIER "${component}" key)
  if(NOT "${before_${key}}" STREQUAL restored)
    message(FATAL_ERROR "Header component fixture restoration failed")
  endif()

  # Unknown components and incomplete publication must also reject the first
  # configuration; retained evidence proves no overwrite occurred.
  prepare_component_fixture("component-drift-${key}" drift)
  file(WRITE "${drift}/${component}" "fixture-owned unknown component\n")
  require_rejection("${drift}" "Zstandard header component identity mismatch"
                    "${component}" "${fresh}/${component}")
  foreach(phase IN ITEMS input output)
    prepare_component_fixture("component-interrupted-${key}-${phase}"
                              interrupted)
    set(PARTIAL "${interrupted}/${component}.flitzzip-component")
    if(phase STREQUAL "input")
      string(APPEND PARTIAL ".raw")
    endif()
    file(WRITE "${PARTIAL}" "fixture-owned incomplete component\n")
    file(RELATIVE_PATH partial_relative "${interrupted}" "${PARTIAL}")
    require_rejection(
      "${interrupted}" "Incomplete or concurrent Zstandard header"
      "${partial_relative}" "${fresh}/${component}")
  endforeach()
endforeach()

foreach(template_file IN LISTS TEMPLATE_FILES)
  string(MAKE_C_IDENTIFIER "${template_file}" template_key)
  file(SHA256 "${TEMPLATE_ROOT}/${template_file}" after)
  if(NOT "${template_${template_key}}" STREQUAL after)
    message(FATAL_ERROR "Dependency-patch test changed its source template")
  endif()
endforeach()

file(SHA256 "${ARCHIVE}" archive_after)
if(NOT archive_before STREQUAL archive_after)
  message(FATAL_ERROR "Dependency patch changed the provenance archive")
endif()
string(CONCAT success_message "Zstandard patch fresh/idempotent/drift/"
              "interruption/provenance checks passed")
message(STATUS "${success_message}")
