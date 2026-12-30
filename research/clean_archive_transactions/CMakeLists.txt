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
  20699 "4ce8d38130d9cee196bd1e98a8b874a875eb19e16c5e672d14203466efa1acf2")
require_exact_role(
  "clean_product_create/flzip_raw_create.cpp"
  2207 "0866ac5df76db6064109abada3b01fbc92c034416e9ced558f2a806db0d40d53")
require_exact_role(
  "clean_product_create/flzip_raw_create.hpp"
  8078 "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3")
require_exact_role(
  "clean_product/flzip_raw_extract_contract.cpp"
  35994 "d64ac19b2e82db006dd7c539d0833d30da8b7124f90b23b12afc9d21c25ce4ac")
require_exact_role(
  "clean_product/flzip_raw_extract_controller.hpp"
  16615 "493a614330711e429804be3a7fe37c6d509592dc410c087be3d57e90f931092d")
require_exact_role(
  "clean_product/flzip_raw_extract.cpp"
  2085 "a4a0fb76c9b7bac079ccc6f55452ed2d5e262c052397a5553d75baefe5f3eb09")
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
  18636 "e6ba463a48461275ed46e0c9324d4c26464bbda21e50ce3c022ea6a1edd34240")
require_exact_role(
  "research/clean_archive_transactions/flzip_decoded_roster.cpp"
  8461 "5669c4bd85efe3266f1f8f100ec4daddd82d54ba226a00c144397975d97f501e")
require_exact_role(
  "research/clean_archive_transactions/flzip_decoded_roster.hpp"
  4448 "f85bc754aeda3f2f3f34989a0263285439d807c01d1899c1c72179be84c7d012")
require_exact_role(
  "research/clean_archive_transactions/flzip_fill_transactions_contract.cpp"
  34312 "19be8af990d0b56ecd949a916da2356878a40cebb441a007b7c8b9f6465b9d46")
require_exact_role(
  "research/clean_archive_transactions/flzip_fill_transactions.cpp"
  7053 "e5dff3d601837f8da7e019632ad81ff8a0daca4ad2446256d6615c3e4b56d3ca")
require_exact_role(
  "research/clean_archive_transactions/flzip_fill_transactions.hpp"
  2608 "7a70fc789f2e0947f4b58b6f4d0621fe59dd92da4f3765b22b2414ed4cc2b08e")
require_exact_role(
  "research/clean_raw_fill/flzip_raw_fill.cpp"
  21541 "3a4b1150de6bf930b3379498d623937d8be3c886e457c4faeaf83f0125bf0f4d")
require_exact_role(
  "research/clean_raw_fill/flzip_raw_fill.hpp"
  3812 "8801bae1850956958c3f20443ac9b931734b5f33bffe1f0771d21304af4aa13b")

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
