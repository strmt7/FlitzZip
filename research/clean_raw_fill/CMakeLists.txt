cmake_minimum_required(VERSION 3.25)

# Independent original ordinary Raw/Fill archive development contract.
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
   OR NOT SOURCE_DIR STREQUAL "${REPO_ROOT}/research/clean_raw_fill"
   OR INSIDE_REPO OR ABOVE_REPO)
  message(FATAL_ERROR "Use independently admitted canonical external roots.")
endif()
option(FLITZ_ENABLE_CLEAN_RAW_FILL_DEV
    "Admit separate original ordinary Raw/Fill wire controls" OFF)
if(NOT FLITZ_ENABLE_CLEAN_RAW_FILL_DEV)
  message(FATAL_ERROR
    "Explicit standalone opt-in required; not a product mode.")
endif()
option(FLITZ_CLEAN_RAW_FILL_SANITIZERS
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
  "clean_product/flzip_raw_multi.cpp"
  15362 "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1")
require_exact_role(
  "clean_product/flzip_raw_multi.hpp"
  2451 "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847")
require_exact_role(
  "research/clean_raw_fill/flzip_raw_fill.cpp"
  21559 "d41eace81612acaae4e5efeeced6128a53b537d89d0bdcccef62bff09a1e0736")
require_exact_role(
  "research/clean_raw_fill/flzip_raw_fill.hpp"
  3852 "b33d4e6c9ea7753a01ad71f3fd3b0d7a7843480d63f1947cbefe7e3aa8fdbdf1")
require_exact_role(
  "research/clean_raw_fill/flzip_raw_fill_contract.cpp"
  22784 "8cea56cd36a5f6e857488c0fe78b1e1475c1df3f5229e22fc61458b77e08c4cb")

project(FlitzZipCleanRawFillDev LANGUAGES CXX)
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
function(fill_compile_profile name)
  target_compile_features(${name} PRIVATE cxx_std_20)
  set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF
    INTERPROCEDURAL_OPTIMIZATION FALSE)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion -Wshadow -Werror -fno-lto)
  if(FLITZ_CLEAN_RAW_FILL_SANITIZERS)
    target_compile_options(${name} PRIVATE -O1 -g
      -fsanitize=address,undefined -fno-omit-frame-pointer
      -fno-sanitize-recover=all -fno-pie)
  else()
    target_compile_options(${name} PRIVATE -O2)
  endif()
endfunction()

enable_testing()
add_library(flitzzip_clean_fill_raw STATIC
  "${REPO_ROOT}/clean_product/flzip_raw_multi.cpp"
  "${REPO_ROOT}/clean_product/flzip_raw_multi.hpp")
target_include_directories(flitzzip_clean_fill_raw PUBLIC
  "${REPO_ROOT}/clean_product")
fill_compile_profile(flitzzip_clean_fill_raw)

add_library(flitzzip_clean_fill_facade STATIC
  flzip_raw_fill.cpp flzip_raw_fill.hpp)
target_include_directories(flitzzip_clean_fill_facade PUBLIC
  "${SOURCE_DIR}")
target_link_libraries(flitzzip_clean_fill_facade PUBLIC flitzzip_clean_fill_raw)
fill_compile_profile(flitzzip_clean_fill_facade)

add_executable(flitzzip_clean_fill_contract flzip_raw_fill_contract.cpp)
target_link_libraries(flitzzip_clean_fill_contract PRIVATE
  flitzzip_clean_fill_facade)
fill_compile_profile(flitzzip_clean_fill_contract)
target_link_options(flitzzip_clean_fill_contract PRIVATE -fno-lto)
if(FLITZ_CLEAN_RAW_FILL_SANITIZERS)
  target_link_options(flitzzip_clean_fill_contract PRIVATE
    -fsanitize=address,undefined -no-pie)
endif()
add_test(NAME clean_raw_fill_contract COMMAND flitzzip_clean_fill_contract)
