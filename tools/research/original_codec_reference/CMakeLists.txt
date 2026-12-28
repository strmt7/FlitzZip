cmake_minimum_required(VERSION 3.24)

# Reject nested or noncanonical build paths before compiler discovery.
# Windows path spelling is lexical, not a physical directory identity.
get_filename_component(STANDALONE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(REPO_ROOT "${STANDALONE_SOURCE}/../../.." REALPATH)
get_filename_component(BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
set(REPOSITORY_CMP "${REPO_ROOT}")
set(BINARY_CMP "${BINARY_DIR}")
if(CMAKE_HOST_WIN32)
  string(TOLOWER "${REPOSITORY_CMP}" REPOSITORY_CMP)
  string(TOLOWER "${BINARY_CMP}" BINARY_CMP)
endif()
cmake_path(IS_PREFIX REPOSITORY_CMP "${BINARY_CMP}" NORMALIZE INSIDE_REPO)
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   OR NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL STANDALONE_SOURCE
   OR NOT CMAKE_CURRENT_BINARY_DIR STREQUAL BINARY_DIR
   OR INSIDE_REPO)
  message(FATAL_ERROR
    "Use this standalone source root and a canonical external build directory.")
endif()

project(FlitzZipOriginalBlocksortResearch LANGUAGES CXX)

enable_testing()
set(STOCK_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../../../src/core/rans_block.cpp")
set(STOCK_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/../../../src")

# Register one fixed correctness target from source and optional extra sources.
function(add_original_blocksort_test target source)
  add_executable("${target}" "${source}" ${ARGN})
  target_compile_features("${target}" PRIVATE cxx_std_20)
  set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF)
  target_include_directories("${target}" PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}" "${STOCK_INCLUDE}")
  if(MSVC)
    target_compile_options("${target}" PRIVATE /W4 /WX /permissive-)
  else()
    target_compile_options("${target}" PRIVATE
      -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
  endif()
  add_test(NAME "${target}" COMMAND "${target}")
  set_tests_properties("${target}" PROPERTIES
    LABELS "research;correctness" TIMEOUT 300)
endfunction()

add_original_blocksort_test(blocksort_reference_tests
  blocksort_reference_tests.cpp)
add_original_blocksort_test(lexical_split_reference_tests
  lexical_split_reference_tests.cpp "${STOCK_SOURCE}")
add_original_blocksort_test(blocksort_group_tests
  blocksort_group_tests.cpp "${STOCK_SOURCE}")
add_original_blocksort_test(rank_remap_group_tests
  rank_remap_group_tests.cpp "${STOCK_SOURCE}")
