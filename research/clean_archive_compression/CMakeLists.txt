cmake_minimum_required(VERSION 3.25)

# Original standalone clean archive compression/restore prototype only.
if(CMAKE_HOST_WIN32 OR NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR
    "Separate qualified Linux correctness launcher required.")
endif()
get_filename_component(SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(REPO_ROOT "${SOURCE_DIR}/../.." REALPATH)
get_filename_component(BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
cmake_path(IS_PREFIX REPO_ROOT "${BINARY_DIR}" NORMALIZE INSIDE_REPO)
cmake_path(IS_PREFIX BINARY_DIR "${REPO_ROOT}" NORMALIZE ABOVE_REPO)
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   OR NOT CMAKE_BINARY_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR
   OR NOT SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   OR NOT BINARY_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR
   OR NOT SOURCE_DIR STREQUAL "${REPO_ROOT}/research/clean_archive_compression"
   OR INSIDE_REPO OR ABOVE_REPO)
  message(FATAL_ERROR
    "Use independently admitted canonical source and external build roots.")
endif()
option(FLITZ_ENABLE_CLEAN_ARCHIVE_COMPRESSION_DEV
    "Admit separate original archive compression planning controls" OFF)
if(NOT FLITZ_ENABLE_CLEAN_ARCHIVE_COMPRESSION_DEV)
  message(FATAL_ERROR
    "Explicit standalone opt-in required; not a product mode.")
endif()
option(FLITZ_ENABLE_CLEAN_COMPLETE_ARCHIVE_DEV
    "Admit separate original complete archive wire controls" OFF)
option(FLITZ_CLEAN_ARCHIVE_COMPRESSION_SANITIZERS
    "Use separate GNU ASan/UBSan correctness profile" OFF)
if(NOT CMAKE_GENERATOR STREQUAL "Ninja"
   OR NOT "${CMAKE_GENERATOR_PLATFORM}" STREQUAL ""
   OR NOT "${CMAKE_GENERATOR_TOOLSET}" STREQUAL ""
   OR NOT IS_ABSOLUTE "${CMAKE_CXX_COMPILER}"
   OR NOT IS_ABSOLUTE "${CMAKE_MAKE_PROGRAM}"
   OR NOT IS_ABSOLUTE "${CMAKE_LINKER}"
   OR NOT IS_ABSOLUTE "${CMAKE_AR}"
   OR NOT IS_ABSOLUTE "${CMAKE_RANLIB}")
  message(FATAL_ERROR "Use the separately admitted exact GNU toolchain.")
endif()

# Check a fixed tracked role before any configured build. This is a path and
# byte equality check, not physical owner authority or a tool signature proof.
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
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${role_path}")
endfunction()

require_exact_role(
  "clean_product/flzip_raw_multi.cpp"
  15362 "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1")
require_exact_role(
  "clean_product/flzip_raw_multi.hpp"
  2451 "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847")
require_exact_role(
  "research/clean_archive_compression/flzip_compression_plan.cpp"
  17692 "c7268005bec904cc4b87d69fbdf1b1163a30fa6f649a242a013ac108af74836d")
require_exact_role(
  "research/clean_archive_compression/flzip_compression_plan.hpp"
  4302 "93706ca6813699f5f9ab7b1b14de2866af77ed6322bae7ab4ca8daa1e59f46dc")
require_exact_role(
  "research/clean_archive_compression/flzip_compression_plan_contract.cpp"
  20849 "126f5f7a4e1283ae37258f5cbc09c85723fcc3335a2a41b92a9812e9ce0da78e")
require_exact_role(
  "research/common_cpu_block/block_codec_v1.cpp"
  27906 "c8a5ae8e77ea326d8fbf3b2270e1ca9cc3a4f4473634a8f5633ed457424e088f")
require_exact_role(
  "research/common_cpu_block/block_codec_v1.hpp"
  3194 "4f141e3f81a536f1ab9c6c5969e69758e8d1ac2bc55883c8608578b6fd771dbe")
require_exact_role(
  "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp"
  837 "0426453b861402b385ca0fb3972e9e6c2b84d29890923a495c37c0a7bd51bdee")
require_exact_role(
  "research/common_cpu_block/block_codec_v1_wire.hpp"
  9047 "870c1c8ffda16a3132810133a09bc1bbe2fe3ea167637c98a5805dd4be3aa908")
require_exact_role(
  "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp"
  11466 "467eb3d021385715954c74b1a15427eb105045836ded53ef49e6c869bac44214")
require_exact_role(
  "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp"
  10869 "fd3f853b0642b07ad29f536b64e85c850066e17a882e05e95345fbfb914296af")
require_exact_role(
  "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp"
  14012 "3f65130e6f52121fde79b9981b2875cfe3f84a2cabc5ff4063f5eac34c86b6d5")
require_exact_role(
  "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp"
  1308 "5add6c1f5de679dbb35c6751b99e6519162eac5ecc17c6c338f1f1a9d5e604e6")
require_exact_role(
  "research/decimal_lane/context_rank/context_rank_frame.hpp"
  11003 "60b9be936defadd2d1d7ee661ea2566c2d5a98881ca7d74c39fc14fe4badc18d")
require_exact_role(
  "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp"
  11312 "11a83e720194730cdadcb663fbaab2a4d1a0126ffaab94787c63077f49e80575")
require_exact_role(
  "research/decimal_lane/context_rank/context_rank_oracle.hpp"
  12302 "a73e03dd90074ee96255c77852af45619d378ea64d17ec934ac9e1a99ab9d1c3")
require_exact_role(
  "research/decimal_lane/context_rank/context_rank_reference.hpp"
  15402 "b12de86c4eaccb9c9565152076715a7a15ab3f2e31d926319eba2366404ad5a2")
require_exact_role(
  "research/decimal_lane/context_rank/cr_jl_oracle.hpp"
  16867 "f8c4de6038ecd04def57cae534dd03bf226981d128b78ba7fbd39062a7890627")
require_exact_role(
  "research/decimal_lane/context_rank/cr_jl_reference.hpp"
  16576 "0a02a766ab47697089be0a8257287a8171c74a096cd7a6af5646e80bc815e6b2")
require_exact_role(
  "research/decimal_lane/context_rank/cr_jl_types.hpp"
  1579 "2dd255743f43df0829cea98c5f6f7d8a72c53c4537b5059cd71f4072c3cd1c65")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp"
  18753 "150b662c71824f8af544997ab4b92112c220cb6f37c96ccecbc589609bc3d4d5")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp"
  19065 "1906b22e3c34689169e1af19bae66f89792ca60594aa744efbcc41844eadffc0")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp"
  16072 "975b2d7e8d346ccd777a895a7ca09af1737a14b7f68871af45c23b3d8fb641eb")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp"
  15647 "120e1a5268f1e3e64d852db0bc355f41ffd8a6e8c8b90819bc32fbc0d5bc0b7e")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp"
  18893 "c1838a4b1eb2a56ae37c7802cd6410f4c0c346be40aaa8a9534558f3c01e308a")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp"
  18339 "cf3a81814f4e09a87a4280496140b16541ecb1bdb034b8a36e050fb2ddf45423")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp"
  11826 "85afb195a08e614ca8ddc85006812766903dfbaf899404fa783b71e49fee26ec")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp"
  11509 "10352a4984b359c54a795e29a96dc165e082831e8b15e9854592fcf334469480")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp"
  17566 "7344c479f733d233decfe773fca762060b9bacb741f296e6c61cbee0d94bbc5e")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp"
  17894 "45b95d0d02a15a779cf4e6d2a8dd38b846a0aafc6d07d5b127fd3fde71474e09")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp"
  18646 "fa8e60e1313a32b5970ae3d57400d16f0917765a618e73f838962af657504eeb")
require_exact_role(
  "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp"
  17087 "c06db97dcbfdaf3d1bdfbba8be804112e042c190ee6ff06e150ccc27dd5733ab")
require_exact_role(
  "research/decimal_lane/context_rank/cr_jt_oracle.hpp"
  13366 "36993df8a686b4aea41e0b28083de69997fe33bc1871a21825acd5937b8c7575")
require_exact_role(
  "research/decimal_lane/context_rank/cr_jt_reference.hpp"
  14102 "64a8bf7bdb47c9cd4c6726b72aa2fb0e967b275242d5234b7a0e1676db40be45")
require_exact_role(
  "research/decimal_lane/context_rank/cr_jt_types.hpp"
  2258 "0ba6b7b001d4ff8b79fe9fdb742ff551c9761a977a12d5285eaea7d72e3bdff9")
require_exact_role(
  "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp"
  22230 "cf21ef973b481e3ff59ebf24a4a97cfc4a92f23048836ea511fb22c6e8df673b")
require_exact_role(
  "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp"
  4031 "a8674defbd19a3b5844d5347af5ad4194b38a0c205cea64d3280956e4277553d")
require_exact_role(
  "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp"
  2199 "9e2cb1dde3919306bb7dedcd53ff7d7bc8517b92964607aead5f2224a94e77e9")

if(FLITZ_ENABLE_CLEAN_COMPLETE_ARCHIVE_DEV)
  require_exact_role(
    "research/clean_archive_compression/flzip_complete_archive.hpp"
    6799 "2dc76e1ed8d7e9e81ac515291bb5489699bba082861f4f67964c41752b369c21")
  require_exact_role(
    "research/clean_archive_compression/flzip_complete_archive.cpp"
    28967 "b6e5e8388fea3b714a4735a70bf3e3c3eeb920d37e71953c2d4114a423b9d9c8")
  require_exact_role(
    "research/clean_archive_compression/flzip_complete_archive_contract.cpp"
    29986 "5df8d2f01b51d03ced813da95349089385888714a1382daec83fca4669970864")
endif()

project(FlitzZipCleanArchiveCompressionDev LANGUAGES CXX)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES
  "^(x86_64|AMD64)$" OR CMAKE_CROSSCOMPILING OR CMAKE_CONFIGURATION_TYPES OR
  NOT CMAKE_BUILD_TYPE STREQUAL "" OR NOT CMAKE_CXX_FLAGS STREQUAL "" OR NOT
  CMAKE_EXE_LINKER_FLAGS STREQUAL "" OR CMAKE_INTERPROCEDURAL_OPTIMIZATION)
  message(FATAL_ERROR "Exact x64 single-configuration profile only.")
endif()
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_CXX_COMPILER_ID
  STREQUAL "GNU" OR NOT CMAKE_CXX_COMPILER_VERSION VERSION_EQUAL "14.2.0")
  message(FATAL_ERROR "Select the separately qualified GNU 14.2.0 profile.")
endif()

# Apply the strict correctness profile separately to each fixed target.
function(plan_compile_profile name)
  target_compile_features(${name} PRIVATE cxx_std_20)
  set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF
    INTERPROCEDURAL_OPTIMIZATION FALSE)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion -Wshadow -Werror -fno-lto)
  if(FLITZ_CLEAN_ARCHIVE_COMPRESSION_SANITIZERS)
    target_compile_options(${name} PRIVATE -O1 -g
      -fsanitize=address,undefined -fno-omit-frame-pointer
      -fno-sanitize-recover=all -fno-pie)
  else()
    target_compile_options(${name} PRIVATE -O2)
  endif()
endfunction()

enable_testing()
add_library(flitzzip_clean_compression_raw STATIC
  "${REPO_ROOT}/clean_product/flzip_raw_multi.cpp"
  "${REPO_ROOT}/clean_product/flzip_raw_multi.hpp")
target_include_directories(flitzzip_clean_compression_raw PUBLIC
  "${REPO_ROOT}/clean_product")
plan_compile_profile(flitzzip_clean_compression_raw)

add_library(flitzzip_clean_compression_common STATIC
  "${REPO_ROOT}/research/common_cpu_block/block_codec_v1.cpp")
target_include_directories(flitzzip_clean_compression_common PUBLIC
  "${REPO_ROOT}/research/common_cpu_block")
target_include_directories(flitzzip_clean_compression_common PRIVATE
  "${REPO_ROOT}"
  "${REPO_ROOT}/research/decimal_lane/context_rank"
  "${REPO_ROOT}/research/decimal_lane/adaptive_context"
  "${REPO_ROOT}/research/private_app_cpu/owned_clean_phrase")
target_compile_definitions(flitzzip_clean_compression_common PRIVATE
  FLITZ_RAM_CLEAN_PHRASE_PROFILE=1)
plan_compile_profile(flitzzip_clean_compression_common)

add_library(flitzzip_clean_compression_plan STATIC
  flzip_compression_plan.cpp flzip_compression_plan.hpp)
target_include_directories(flitzzip_clean_compression_plan PUBLIC
  "${SOURCE_DIR}")
target_link_libraries(flitzzip_clean_compression_plan PUBLIC
  flitzzip_clean_compression_raw flitzzip_clean_compression_common)
plan_compile_profile(flitzzip_clean_compression_plan)

add_executable(flitzzip_clean_compression_contract
  flzip_compression_plan_contract.cpp)
target_link_libraries(flitzzip_clean_compression_contract PRIVATE
  flitzzip_clean_compression_plan)
plan_compile_profile(flitzzip_clean_compression_contract)
target_link_options(flitzzip_clean_compression_contract PRIVATE -fno-lto)
if(FLITZ_CLEAN_ARCHIVE_COMPRESSION_SANITIZERS)
  target_link_options(flitzzip_clean_compression_contract PRIVATE
    -fsanitize=address,undefined -no-pie)
endif()
add_test(NAME clean_archive_compression_contract
  COMMAND flitzzip_clean_compression_contract)


# Experimental complete wire: explicitly independent of the planner-only graph.
if(FLITZ_ENABLE_CLEAN_COMPLETE_ARCHIVE_DEV)
  if(FLITZ_CLEAN_ARCHIVE_COMPRESSION_SANITIZERS)
    # The separately exercised common SAN route avoids a large temporary
    # assembly file; this does not change planner-only compilation.
    target_compile_options(flitzzip_clean_compression_common PRIVATE -pipe)
  endif()
  add_library(flitzzip_clean_complete_archive STATIC
    flzip_complete_archive.cpp flzip_complete_archive.hpp)
  target_include_directories(flitzzip_clean_complete_archive PUBLIC
    "${SOURCE_DIR}")
  target_include_directories(flitzzip_clean_complete_archive PRIVATE
    "${REPO_ROOT}/research/private_app_cpu/owned_clean_phrase")
  target_link_libraries(flitzzip_clean_complete_archive PUBLIC
    flitzzip_clean_compression_raw flitzzip_clean_compression_common)
  plan_compile_profile(flitzzip_clean_complete_archive)
  target_compile_options(flitzzip_clean_complete_archive PRIVATE -pthread)

  add_executable(flitzzip_clean_complete_archive_contract
    flzip_complete_archive_contract.cpp)
  target_include_directories(flitzzip_clean_complete_archive_contract PRIVATE
    "${REPO_ROOT}/research/private_app_cpu/owned_clean_phrase")
  target_link_libraries(flitzzip_clean_complete_archive_contract PRIVATE
    flitzzip_clean_complete_archive)
  plan_compile_profile(flitzzip_clean_complete_archive_contract)
  target_compile_options(flitzzip_clean_complete_archive_contract PRIVATE
    -pthread)
  target_link_options(flitzzip_clean_complete_archive_contract PRIVATE
    -fno-lto -pthread)
  if(FLITZ_CLEAN_ARCHIVE_COMPRESSION_SANITIZERS)
    target_link_options(flitzzip_clean_complete_archive_contract PRIVATE
      -fsanitize=address,undefined -no-pie)
  endif()
  add_test(NAME clean_complete_archive_contract
    COMMAND flitzzip_clean_complete_archive_contract)
endif()
