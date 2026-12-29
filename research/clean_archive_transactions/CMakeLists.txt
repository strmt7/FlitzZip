cmake_minimum_required(VERSION 3.25)

# Independent original bounded archive transaction development contract.
if(CMAKE_HOST_WIN32 OR NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Separate qualified Linux correctness launcher required.")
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
   OR NOT SOURCE_DIR STREQUAL "${REPO_ROOT}/research/clean_archive_transactions"
   OR INSIDE_REPO OR ABOVE_REPO)
  message(FATAL_ERROR "Use independently admitted canonical external roots.")
endif()
option(FLITZ_ENABLE_CLEAN_ARCHIVE_TRANSACTIONS_DEV
    "Admit separate original archive transactions" OFF)
if(NOT FLITZ_ENABLE_CLEAN_ARCHIVE_TRANSACTIONS_DEV)
  message(FATAL_ERROR
    "Explicit standalone opt-in required; not a product mode.")
endif()
option(FLITZ_CLEAN_ARCHIVE_TRANSACTION_SANITIZERS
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

# Check a fixed tracked role before project. Byte equality is neither
# independent physical ownership nor stock toolchain authority.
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
  "clean_product_create/flzip_raw_create_contract.cpp"
  27402 "1132b2ddeeba4a0252d6ea65e6d42c1a56adc70a1a83f1c04f2cf1c20066ac4f")
require_exact_role(
  "clean_product_create/flzip_raw_create_controller.hpp"
  20703 "951ce679e74d1311b5c12d0e136ade23a825b9dc8d77d63f45f7d53f98bcf6d8")
require_exact_role(
  "clean_product_create/flzip_raw_create.cpp"
  2195 "f758e1873c906c23d2cfef1180876f7e90e9a60ad3cde0bb3fc6eccf0e1d91cd")
require_exact_role(
  "clean_product_create/flzip_raw_create.hpp"
  8078 "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3")
require_exact_role(
  "clean_product/flzip_raw_extract_contract.cpp"
  35994 "d64ac19b2e82db006dd7c539d0833d30da8b7124f90b23b12afc9d21c25ce4ac")
require_exact_role(
  "clean_product/flzip_raw_extract_controller.hpp"
  16608 "390c6b427771116163eba67d14eae21a7d7a9c45d395661e427610bb7ad8a872")
require_exact_role(
  "clean_product/flzip_raw_extract.cpp"
  2073 "249f7a95501837711020050d5a8b84667e6a9bdea6c6794b56c78f3a246d8841")
require_exact_role(
  "clean_product/flzip_raw_extract.hpp"
  6808 "9d9e00410aaea326a14f17b4216883da87ea42c3d351d6d595b66555c4b9fe22")
require_exact_role(
  "clean_product/flzip_raw_multi.cpp"
  15362 "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1")
require_exact_role(
  "clean_product/flzip_raw_multi.hpp"
  2451 "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847")
require_exact_role(
  "research/clean_archive_transactions/flzip_decoded_roster_contract.cpp"
  18571 "656806cda3a978e5a44e6745424dff08089527eecbed0d94ea178d5252399b49")
require_exact_role(
  "research/clean_archive_transactions/flzip_decoded_roster.cpp"
  8535 "e9dc00d0fef9a6e8ebdb407552f06dfad5daf488115ca5029f259e90a80a69d3")
require_exact_role(
  "research/clean_archive_transactions/flzip_decoded_roster.hpp"
  4296 "69a4749fc67306691e8c5e361ca34532b456f923aa3dd9226cb646e99b99a9ce")
require_exact_role(
  "research/clean_archive_transactions/flzip_fill_transactions_contract.cpp"
  34353 "a0a0b20ce9c89de59823afcdd36b063d913253609d58245c76a6b9000e15d8fd")
require_exact_role(
  "research/clean_archive_transactions/flzip_fill_transactions.cpp"
  7119 "10d37b350d77dbe25cc4e0a1711ce9361f36a3d37068edd38c43c670d4441b4d")
require_exact_role(
  "research/clean_archive_transactions/flzip_fill_transactions.hpp"
  2608 "7a70fc789f2e0947f4b58b6f4d0621fe59dd92da4f3765b22b2414ed4cc2b08e")
require_exact_role(
  "research/clean_raw_fill/flzip_raw_fill.cpp"
  21559 "d41eace81612acaae4e5efeeced6128a53b537d89d0bdcccef62bff09a1e0736")
require_exact_role(
  "research/clean_raw_fill/flzip_raw_fill.hpp"
  3852 "b33d4e6c9ea7753a01ad71f3fd3b0d7a7843480d63f1947cbefe7e3aa8fdbdf1")

project(FlitzZipCleanArchiveTransactionsDev LANGUAGES CXX)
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
function(transaction_compile_profile name)
  target_compile_features(${name} PRIVATE cxx_std_20)
  set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF
    INTERPROCEDURAL_OPTIMIZATION FALSE)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion -Wshadow -Werror -fno-lto)
  if(FLITZ_CLEAN_ARCHIVE_TRANSACTION_SANITIZERS)
    target_compile_options(${name} PRIVATE -O1 -g
      -fsanitize=address,undefined -fno-omit-frame-pointer
      -fno-sanitize-recover=all -fno-pie)
  else()
    target_compile_options(${name} PRIVATE -O2)
  endif()
endfunction()

enable_testing()
add_library(flitzzip_clean_tx_raw STATIC
  "${REPO_ROOT}/clean_product/flzip_raw_multi.cpp"
  "${REPO_ROOT}/clean_product/flzip_raw_multi.hpp")
target_include_directories(flitzzip_clean_tx_raw PUBLIC
  "${REPO_ROOT}/clean_product")
transaction_compile_profile(flitzzip_clean_tx_raw)

add_library(flitzzip_clean_tx_raw_create STATIC
  "${REPO_ROOT}/clean_product_create/flzip_raw_create.cpp"
  "${REPO_ROOT}/clean_product_create/flzip_raw_create.hpp"
  "${REPO_ROOT}/clean_product_create/flzip_raw_create_controller.hpp")
target_include_directories(flitzzip_clean_tx_raw_create PUBLIC
  "${REPO_ROOT}/clean_product_create")
target_link_libraries(flitzzip_clean_tx_raw_create PUBLIC
  flitzzip_clean_tx_raw)
transaction_compile_profile(flitzzip_clean_tx_raw_create)

add_library(flitzzip_clean_tx_raw_extract STATIC
  "${REPO_ROOT}/clean_product/flzip_raw_extract.cpp"
  "${REPO_ROOT}/clean_product/flzip_raw_extract.hpp"
  "${REPO_ROOT}/clean_product/flzip_raw_extract_controller.hpp")
target_link_libraries(flitzzip_clean_tx_raw_extract PUBLIC
  flitzzip_clean_tx_raw)
transaction_compile_profile(flitzzip_clean_tx_raw_extract)

add_library(flitzzip_clean_tx_fill STATIC
  "${REPO_ROOT}/research/clean_raw_fill/flzip_raw_fill.cpp"
  "${REPO_ROOT}/research/clean_raw_fill/flzip_raw_fill.hpp")
target_include_directories(flitzzip_clean_tx_fill PUBLIC
  "${REPO_ROOT}/research/clean_raw_fill")
target_link_libraries(flitzzip_clean_tx_fill PUBLIC flitzzip_clean_tx_raw)
transaction_compile_profile(flitzzip_clean_tx_fill)

add_library(flitzzip_clean_tx_roster STATIC
  flzip_decoded_roster.cpp flzip_decoded_roster.hpp)
target_include_directories(flitzzip_clean_tx_roster PUBLIC "${SOURCE_DIR}")
target_link_libraries(flitzzip_clean_tx_roster PUBLIC flitzzip_clean_tx_fill)
transaction_compile_profile(flitzzip_clean_tx_roster)

add_library(flitzzip_clean_tx_facade STATIC
  flzip_fill_transactions.cpp flzip_fill_transactions.hpp)
target_include_directories(flitzzip_clean_tx_facade PUBLIC
  "${SOURCE_DIR}"
  "${REPO_ROOT}/clean_product"
  "${REPO_ROOT}/clean_product_create")
target_link_libraries(flitzzip_clean_tx_facade PUBLIC
  flitzzip_clean_tx_roster)
transaction_compile_profile(flitzzip_clean_tx_facade)

add_executable(flitzzip_clean_tx_raw_create_contract
  "${REPO_ROOT}/clean_product_create/flzip_raw_create_contract.cpp")
target_link_libraries(flitzzip_clean_tx_raw_create_contract PRIVATE
  flitzzip_clean_tx_raw_create)
add_executable(flitzzip_clean_tx_raw_extract_contract
  "${REPO_ROOT}/clean_product/flzip_raw_extract_contract.cpp")
target_link_libraries(flitzzip_clean_tx_raw_extract_contract PRIVATE
  flitzzip_clean_tx_raw_extract)
add_executable(flitzzip_clean_tx_roster_contract
  flzip_decoded_roster_contract.cpp)
target_link_libraries(flitzzip_clean_tx_roster_contract PRIVATE
  flitzzip_clean_tx_roster)
add_executable(flitzzip_clean_tx_contract
  flzip_fill_transactions_contract.cpp)
target_link_libraries(flitzzip_clean_tx_contract PRIVATE
  flitzzip_clean_tx_facade flitzzip_clean_tx_raw_create
  flitzzip_clean_tx_raw_extract)

foreach(target IN ITEMS
    flitzzip_clean_tx_raw_create_contract
    flitzzip_clean_tx_raw_extract_contract
    flitzzip_clean_tx_roster_contract
    flitzzip_clean_tx_contract)
  transaction_compile_profile(${target})
  target_link_options(${target} PRIVATE -fno-lto)
  if(FLITZ_CLEAN_ARCHIVE_TRANSACTION_SANITIZERS)
    target_link_options(${target} PRIVATE
      -fsanitize=address,undefined -no-pie)
  endif()
endforeach()
add_test(NAME clean_tx_raw_create_contract
  COMMAND flitzzip_clean_tx_raw_create_contract)
add_test(NAME clean_tx_raw_extract_contract
  COMMAND flitzzip_clean_tx_raw_extract_contract)
add_test(NAME clean_tx_decoded_roster_contract
  COMMAND flitzzip_clean_tx_roster_contract)
add_test(NAME clean_tx_fill_contract
  COMMAND flitzzip_clean_tx_contract)
