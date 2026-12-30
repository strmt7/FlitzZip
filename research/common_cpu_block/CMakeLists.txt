cmake_minimum_required(VERSION 3.25)

# Original standalone common scalar block codec correctness target only.
get_filename_component(SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(REPO_ROOT "${SOURCE_DIR}/../.." REALPATH)
get_filename_component(BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
string(FIND "${BINARY_DIR}/" "${REPO_ROOT}/" INSIDE_REPO)
if(CMAKE_HOST_WIN32)
  # Fold only this lexical comparison; it is not physical-path authority.
  string(TOLOWER "${BINARY_DIR}/" WINDOWS_BINARY)
  string(TOLOWER "${REPO_ROOT}/" WINDOWS_REPO)
  string(TOLOWER "${SOURCE_DIR}/" WINDOWS_SOURCE)
  string(FIND "${WINDOWS_BINARY}" "${WINDOWS_REPO}" WINDOWS_INSIDE_REPO)
  string(FIND "${WINDOWS_BINARY}" "${WINDOWS_SOURCE}" WINDOWS_INSIDE_SOURCE)
  if(WINDOWS_INSIDE_REPO EQUAL 0 OR WINDOWS_INSIDE_SOURCE EQUAL 0)
    message(FATAL_ERROR "Windows lexical source/repository alias refused.")
  endif()
  message(FATAL_ERROR
    "Windows correctness HOLD before project: separately qualified physical "
    "launcher required.")
endif()
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   OR NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL SOURCE_DIR
   OR NOT CMAKE_CURRENT_BINARY_DIR STREQUAL BINARY_DIR
   OR INSIDE_REPO EQUAL 0)
  message(FATAL_ERROR
    "Select this standalone source and a fresh canonical external build.")
endif()

option(FLITZ_ENABLE_COMMON_CPU_BLOCK_CODEC_V1_DEV
    "Admit separate original common CPU block codec V1 correctness only" OFF)
if(NOT FLITZ_ENABLE_COMMON_CPU_BLOCK_CODEC_V1_DEV)
  message(FATAL_ERROR
    "Explicit standalone opt-in required; not a product mode.")
endif()
option(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV
    "Select separate prospective x64 MSVC correctness profile" OFF)
option(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS
    "Select separate GNU ASan/UBSan controls" OFF)
option(FLITZ_ENABLE_COMMON_CPU_BLOCK_FAST_NOMATCH_DEV
    "Admit separate explicit V1 no-match correctness controls" OFF)
option(FLITZ_ENABLE_COMMON_CPU_PAID_RECORD_LANE_DEV
    "Admit separate original paid record-lane correctness controls" OFF)
if(FLITZ_ENABLE_COMMON_CPU_PAID_RECORD_LANE_DEV)
  string(FIND "${REPO_ROOT}/" "${BINARY_DIR}/" RECORD_LANE_REPO_IN_BINARY)
  if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV
      OR BINARY_DIR STREQUAL "/" OR RECORD_LANE_REPO_IN_BINARY EQUAL 0)
    message(FATAL_ERROR
      "Paid record-lane controls require a disjoint GNU build route.")
  endif()
endif()
if(NOT CMAKE_GENERATOR STREQUAL "Ninja"
   OR NOT "${CMAKE_GENERATOR_PLATFORM}" STREQUAL ""
   OR NOT "${CMAKE_GENERATOR_TOOLSET}" STREQUAL ""
   OR NOT IS_ABSOLUTE "${CMAKE_CXX_COMPILER}"
   OR NOT IS_ABSOLUTE "${CMAKE_MAKE_PROGRAM}"
   OR NOT IS_ABSOLUTE "${CMAKE_LINKER}"
   OR NOT IS_ABSOLUTE "${CMAKE_AR}")
  message(FATAL_ERROR
    "Use the separately admitted exact compiler, Ninja and archive/link "
    "route; no discovery.")
endif()
if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV)
  if(NOT CMAKE_HOST_WIN32 OR FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS
     OR NOT IS_ABSOLUTE "${CMAKE_RC_COMPILER}" OR NOT IS_ABSOLUTE "${CMAKE_MT}")
    message(FATAL_ERROR
      "Separate x64 Windows MSVC correctness only, no sanitizer or fallback "
      "profile.")
  endif()
  cmake_policy(SET CMP0091 NEW)
  if(DEFINED CMAKE_MSVC_RUNTIME_LIBRARY
     AND NOT CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "MultiThreadedDLL")
    message(FATAL_ERROR
      "The private MSVC correctness route requires the selected dynamic "
      "release runtime.")
  endif()
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
else()
  if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux"
     OR NOT IS_ABSOLUTE "${CMAKE_RANLIB}")
    message(FATAL_ERROR
      "Separate x64 GNU correctness and exact archive-index route only.")
  endif()
endif()

project(FlitzCommonCpuBlockCodecV1Dev LANGUAGES CXX)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES
  "^(x86_64|AMD64)$" OR CMAKE_CROSSCOMPILING OR CMAKE_CONFIGURATION_TYPES OR
  NOT CMAKE_BUILD_TYPE STREQUAL "" OR NOT CMAKE_CXX_FLAGS STREQUAL "" OR NOT
  CMAKE_EXE_LINKER_FLAGS STREQUAL "" OR CMAKE_INTERPROCEDURAL_OPTIMIZATION)
  message(FATAL_ERROR
    "Exact x64 single-configuration profile; no default flags or LTO.")
endif()
if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Windows" OR NOT CMAKE_CXX_COMPILER_ID
    STREQUAL "MSVC" OR NOT CMAKE_CXX_COMPILER_VERSION VERSION_EQUAL
    "19.52.37032" OR NOT MSVC_VERSION EQUAL 1952 OR NOT
    CMAKE_MSVC_RUNTIME_LIBRARY STREQUAL "MultiThreadedDLL")
    message(FATAL_ERROR
      "Prospective exact x64 MSVC correctness profile only, no fallback.")
  endif()
else()
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_CXX_COMPILER_ID
    STREQUAL "GNU" OR NOT CMAKE_CXX_COMPILER_VERSION VERSION_EQUAL "14.2.0")
    message(FATAL_ERROR
      "Select the separately qualified GNU 14.2.0 direct correctness profile.")
  endif()
endif()

# Check a fixed tracked source role before any configured build.
function(require_exact_role name extent digest)
  set(role_path "${REPO_ROOT}/${name}")
  get_filename_component(CANONICAL "${role_path}" REALPATH)
  if(NOT CANONICAL STREQUAL role_path OR IS_SYMLINK "${role_path}"
     OR NOT EXISTS "${role_path}" OR IS_DIRECTORY "${role_path}")
    message(FATAL_ERROR "Exact original ordinary source role required.")
  endif()
  file(SIZE "${role_path}" OBSERVED_EXTENT)
  file(SHA256 "${role_path}" OBSERVED_DIGEST)
  if(NOT OBSERVED_EXTENT EQUAL extent OR NOT OBSERVED_DIGEST STREQUAL digest)
    message(FATAL_ERROR
      "Original source role changed; requalification required.")
  endif()
endfunction()

require_exact_role("research/common_cpu_block/block_codec_v1.cpp" 27906
    "c8a5ae8e77ea326d8fbf3b2270e1ca9cc3a4f4473634a8f5633ed457424e088f")
require_exact_role("research/common_cpu_block/block_codec_v1.hpp" 3194
    "4f141e3f81a536f1ab9c6c5969e69758e8d1ac2bc55883c8608578b6fd771dbe")
require_exact_role("research/common_cpu_block/block_codec_v1_fast_nomatch.hpp"
  837 "0426453b861402b385ca0fb3972e9e6c2b84d29890923a495c37c0a7bd51bdee")
require_exact_role(
  "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp" 9711
  "51bafa22e88261988090e46e838ed2fa44fbdea7ac5277ec054403bf8266434f")
require_exact_role(
  "research/common_cpu_block/block_codec_v1_public_consumer.cpp" 570
  "35404f3d3cb29b8d8694aa489be1e490aaed1e21598e5329595d66297fc838eb")
require_exact_role("research/common_cpu_block/block_codec_v1_test_fixtures.hpp"
  15165 "99abf6fdc1768725b5cd49017d6c0ef749005f9ba51cd3c25e7a498269db0f25")
require_exact_role("research/common_cpu_block/block_codec_v1_tests.cpp" 32281
    "0b26bc7d5dc900a13fa2846918cf20705dbd46750f660ef527c9b1b0b45b4138")
require_exact_role("research/common_cpu_block/block_codec_v1_wire.hpp" 9047
    "870c1c8ffda16a3132810133a09bc1bbe2fe3ea167637c98a5805dd4be3aa908")
require_exact_role(
  "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp" 11466
  "467eb3d021385715954c74b1a15427eb105045836ded53ef49e6c869bac44214")
require_exact_role(
  "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp" 10869
  "fd3f853b0642b07ad29f536b64e85c850066e17a882e05e95345fbfb914296af")
require_exact_role(
  "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp" 14012
  "3f65130e6f52121fde79b9981b2875cfe3f84a2cabc5ff4063f5eac34c86b6d5")
require_exact_role(
  "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp" 1308
  "5add6c1f5de679dbb35c6751b99e6519162eac5ecc17c6c338f1f1a9d5e604e6")
require_exact_role("research/decimal_lane/context_rank/context_rank_frame.hpp"
  11003 "60b9be936defadd2d1d7ee661ea2566c2d5a98881ca7d74c39fc14fe4badc18d")
require_exact_role(
  "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp" 11312
  "11a83e720194730cdadcb663fbaab2a4d1a0126ffaab94787c63077f49e80575")
require_exact_role("research/decimal_lane/context_rank/context_rank_oracle.hpp"
  12302 "a73e03dd90074ee96255c77852af45619d378ea64d17ec934ac9e1a99ab9d1c3")
require_exact_role(
  "research/decimal_lane/context_rank/context_rank_reference.hpp" 15402
  "b12de86c4eaccb9c9565152076715a7a15ab3f2e31d926319eba2366404ad5a2")
require_exact_role("research/decimal_lane/context_rank/cr_jl_oracle.hpp" 16867
    "f8c4de6038ecd04def57cae534dd03bf226981d128b78ba7fbd39062a7890627")
require_exact_role("research/decimal_lane/context_rank/cr_jl_reference.hpp"
  16576 "0a02a766ab47697089be0a8257287a8171c74a096cd7a6af5646e80bc815e6b2")
require_exact_role("research/decimal_lane/context_rank/cr_jl_types.hpp" 1579
    "2dd255743f43df0829cea98c5f6f7d8a72c53c4537b5059cd71f4072c3cd1c65")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp" 18753
  "150b662c71824f8af544997ab4b92112c220cb6f37c96ccecbc589609bc3d4d5")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp" 19065
  "1906b22e3c34689169e1af19bae66f89792ca60594aa744efbcc41844eadffc0")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp" 16072
  "975b2d7e8d346ccd777a895a7ca09af1737a14b7f68871af45c23b3d8fb641eb")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp" 15647
  "120e1a5268f1e3e64d852db0bc355f41ffd8a6e8c8b90819bc32fbc0d5bc0b7e")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp" 18893
  "c1838a4b1eb2a56ae37c7802cd6410f4c0c346be40aaa8a9534558f3c01e308a")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp" 18339
  "cf3a81814f4e09a87a4280496140b16541ecb1bdb034b8a36e050fb2ddf45423")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp" 11826
  "85afb195a08e614ca8ddc85006812766903dfbaf899404fa783b71e49fee26ec")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp" 11509
  "10352a4984b359c54a795e29a96dc165e082831e8b15e9854592fcf334469480")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp" 17566
  "7344c479f733d233decfe773fca762060b9bacb741f296e6c61cbee0d94bbc5e")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp" 17894
  "45b95d0d02a15a779cf4e6d2a8dd38b846a0aafc6d07d5b127fd3fde71474e09")
require_exact_role("research/decimal_lane/context_rank/cr_joint_tail_frame.hpp"
  18646 "fa8e60e1313a32b5970ae3d57400d16f0917765a618e73f838962af657504eeb")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp" 17087
  "c06db97dcbfdaf3d1bdfbba8be804112e042c190ee6ff06e150ccc27dd5733ab")
require_exact_role("research/decimal_lane/context_rank/cr_jt_oracle.hpp" 13366
    "36993df8a686b4aea41e0b28083de69997fe33bc1871a21825acd5937b8c7575")
require_exact_role("research/decimal_lane/context_rank/cr_jt_reference.hpp"
  14102 "64a8bf7bdb47c9cd4c6726b72aa2fb0e967b275242d5234b7a0e1676db40be45")
require_exact_role("research/decimal_lane/context_rank/cr_jt_types.hpp" 2258
    "0ba6b7b001d4ff8b79fe9fdb742ff551c9761a977a12d5285eaea7d72e3bdff9")
require_exact_role(
  "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp"
  22230 "cf21ef973b481e3ff59ebf24a4a97cfc4a92f23048836ea511fb22c6e8df673b")
require_exact_role(
  "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp" 4031
  "a8674defbd19a3b5844d5347af5ad4194b38a0c205cea64d3280956e4277553d")
require_exact_role(
  "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp" 2199
  "9e2cb1dde3919306bb7dedcd53ff7d7bc8517b92964607aead5f2224a94e77e9")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Apply the fixed compiler-specific strict correctness profile.
function(block_compile_profile name)
  target_compile_features(${name} PRIVATE cxx_std_20)
  set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF
    INTERPROCEDURAL_OPTIMIZATION FALSE)
  if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV)
    set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY
      MultiThreadedDLL
    )
    target_compile_options(${name} PRIVATE /W4 /WX /permissive- /Zc:__cplusplus
        /Zc:preprocessor /EHsc /utf-8 /O2 /GL- /nologo
        /sourceDependencies "${BINARY_DIR}/${name}.deps.json")
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wconversion
        -Wsign-conversion -Wshadow -Werror -fno-lto)
    if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS)
      target_compile_options(${name} PRIVATE -O1 -g -fsanitize=address,undefined
          -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie)
    else()
      target_compile_options(${name} PRIVATE -O2)
    endif()
  endif()
endfunction()

# Select only the original clean compatibility profile and local roles.
function(block_private_profile name)
  target_compile_definitions(${name} PRIVATE FLITZ_RAM_CLEAN_PHRASE_PROFILE=1)
  target_include_directories(${name} PRIVATE
      "${REPO_ROOT}"
      "${REPO_ROOT}/research/decimal_lane/context_rank"
      "${REPO_ROOT}/research/decimal_lane/adaptive_context"
      "${REPO_ROOT}/research/private_app_cpu/owned_clean_phrase")
endfunction()

add_library(flitz_common_cpu_block_v1 STATIC block_codec_v1.cpp)
target_include_directories(flitz_common_cpu_block_v1 PUBLIC "${SOURCE_DIR}")
block_compile_profile(flitz_common_cpu_block_v1)
block_private_profile(flitz_common_cpu_block_v1)
set_target_properties(flitz_common_cpu_block_v1 PROPERTIES
  ARCHIVE_OUTPUT_DIRECTORY "${BINARY_DIR}")

# Separate consumer object has only the public header and no private profile
# macro.
add_library(flitz_common_cpu_block_v1_public_consumer OBJECT
  block_codec_v1_public_consumer.cpp)
target_include_directories(flitz_common_cpu_block_v1_public_consumer PRIVATE
  "${SOURCE_DIR}")
block_compile_profile(flitz_common_cpu_block_v1_public_consumer)

add_executable(flitz_common_cpu_block_v1_controls block_codec_v1_tests.cpp
    $<TARGET_OBJECTS:flitz_common_cpu_block_v1_public_consumer>)
target_link_libraries(flitz_common_cpu_block_v1_controls PRIVATE
  flitz_common_cpu_block_v1)
block_compile_profile(flitz_common_cpu_block_v1_controls)
block_private_profile(flitz_common_cpu_block_v1_controls)
set_target_properties(flitz_common_cpu_block_v1_controls PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${BINARY_DIR}")
if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV)
  target_link_options(flitz_common_cpu_block_v1_controls PRIVATE /WX
    /INCREMENTAL:NO /MACHINE:X64 /NXCOMPAT /DYNAMICBASE /HIGHENTROPYVA)
else()
  target_link_options(flitz_common_cpu_block_v1_controls PRIVATE -fno-lto)
  if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS)
    target_link_options(flitz_common_cpu_block_v1_controls PRIVATE
      -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
  endif()
endif()
enable_testing()
add_test(NAME flitz_common_cpu_block_v1_correctness
    COMMAND "$<TARGET_FILE:flitz_common_cpu_block_v1_controls>")
set_tests_properties(flitz_common_cpu_block_v1_correctness PROPERTIES
    WORKING_DIRECTORY "${BINARY_DIR}" TIMEOUT 300 LABELS correctness)
if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS)
  set_tests_properties(flitz_common_cpu_block_v1_correctness PROPERTIES
      ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
endif()
# Explicit additional correctness only; never selected by the ordinary V1 API.
if(FLITZ_ENABLE_COMMON_CPU_BLOCK_FAST_NOMATCH_DEV)
  add_executable(flitz_common_cpu_block_v1_fast_nomatch_controls
      block_codec_v1_fast_nomatch_tests.cpp)
  target_link_libraries(flitz_common_cpu_block_v1_fast_nomatch_controls PRIVATE
      flitz_common_cpu_block_v1)
  block_compile_profile(flitz_common_cpu_block_v1_fast_nomatch_controls)
  block_private_profile(flitz_common_cpu_block_v1_fast_nomatch_controls)
  set_target_properties(flitz_common_cpu_block_v1_fast_nomatch_controls
    PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${BINARY_DIR}")
  if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV)
    target_link_options(flitz_common_cpu_block_v1_fast_nomatch_controls PRIVATE
        /WX /INCREMENTAL:NO /MACHINE:X64 /NXCOMPAT /DYNAMICBASE /HIGHENTROPYVA)
  else()
    target_link_options(flitz_common_cpu_block_v1_fast_nomatch_controls PRIVATE
      -fno-lto)
    if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS)
      target_link_options(flitz_common_cpu_block_v1_fast_nomatch_controls
        PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
    endif()
  endif()
  add_test(NAME flitz_common_cpu_block_v1_fast_nomatch_correctness
      COMMAND "$<TARGET_FILE:flitz_common_cpu_block_v1_fast_nomatch_controls>")
  set_tests_properties(flitz_common_cpu_block_v1_fast_nomatch_correctness
    PROPERTIES WORKING_DIRECTORY "${BINARY_DIR}" TIMEOUT 300 LABELS correctness)
  if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS)
    set_tests_properties(flitz_common_cpu_block_v1_fast_nomatch_correctness
      PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
  endif()
endif()
# Original complete-price record-lane research only; no default dispatch.
if(FLITZ_ENABLE_COMMON_CPU_PAID_RECORD_LANE_DEV)
  require_exact_role(
    "research/common_cpu_block/owned_paid_record_lane_v1.cpp"
    20227
    "3c591ec7f2e2b0c707b4f0f5448425bc733d8953c4156825e261297173874444"
  )
  require_exact_role(
    "research/common_cpu_block/owned_paid_record_lane_v1.hpp"
    3671
    "2ff5b5eea58cf13018c57ed5f60343f1bbc928fc03bab81cdda6e50dea6a6dcb"
  )
  require_exact_role(
    "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp"
    22743
    "b1e8d0fb0c6f009d0d56903e3820c2cb4b1b6de67ab63ac1398bf7144fc03838"
  )
  add_library(flitz_paid_record_lane_v1 STATIC
    owned_paid_record_lane_v1.cpp
  )
  target_include_directories(flitz_paid_record_lane_v1 PRIVATE
    "${SOURCE_DIR}"
    "${REPO_ROOT}/research/private_app_cpu/owned_clean_phrase"
  )
  target_link_libraries(flitz_paid_record_lane_v1 PRIVATE
    flitz_common_cpu_block_v1
  )
  block_compile_profile(flitz_paid_record_lane_v1)
  set_target_properties(flitz_paid_record_lane_v1 PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${BINARY_DIR}"
  )
  add_executable(flitz_paid_record_lane_v1_controls
    test_owned_paid_record_lane_v1.cpp
  )
  target_include_directories(flitz_paid_record_lane_v1_controls PRIVATE
    "${SOURCE_DIR}"
    "${REPO_ROOT}/research/private_app_cpu/owned_clean_phrase"
  )
  target_link_libraries(flitz_paid_record_lane_v1_controls PRIVATE
    flitz_paid_record_lane_v1 flitz_common_cpu_block_v1
  )
  block_compile_profile(flitz_paid_record_lane_v1_controls)
  set_target_properties(flitz_paid_record_lane_v1_controls PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${BINARY_DIR}"
  )
  target_link_options(flitz_paid_record_lane_v1_controls PRIVATE -fno-lto)
  if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS)
    target_link_options(flitz_paid_record_lane_v1_controls PRIVATE
      -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie
    )
  endif()
  foreach(mode IN ITEMS
    KAT CASE0 CASE1 CASE2 CASE3 CASE4 CASE5 CASE6 CASE7 CASE8
  )
    add_test(NAME "flitz_paid_record_lane_v1_${mode}"
      COMMAND "$<TARGET_FILE:flitz_paid_record_lane_v1_controls>" "${mode}"
    )
    set_tests_properties("flitz_paid_record_lane_v1_${mode}" PROPERTIES
      WORKING_DIRECTORY "${BINARY_DIR}" TIMEOUT 480 LABELS correctness
      RUN_SERIAL TRUE
    )
    if(FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS)
      set_tests_properties("flitz_paid_record_lane_v1_${mode}"
        PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0"
      )
    endif()
  endforeach()
endif()
# No install, package, external dependency, product/default or device target.
# The origin direct correctness observations are separate; CMake/archive
# unqualified.
# Windows is blocked before project until a separate physical launcher is
# qualified.
