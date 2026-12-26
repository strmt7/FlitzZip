cmake_minimum_required(VERSION 3.24)

# Reject nested, aliased or in-repository builds before compiler discovery.
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" standalone_source)
file(REAL_PATH "${standalone_source}/../../.." repo_root)
file(REAL_PATH "${CMAKE_CURRENT_BINARY_DIR}" binary_dir)
set(repository_cmp "${repo_root}")
set(binary_cmp "${binary_dir}")
if(CMAKE_HOST_WIN32)
  string(TOLOWER "${repository_cmp}" repository_cmp)
  string(TOLOWER "${binary_cmp}" binary_cmp)
endif()
cmake_path(IS_PREFIX repository_cmp "${binary_cmp}" NORMALIZE inside_repo)
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   OR NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL standalone_source
   OR NOT CMAKE_CURRENT_BINARY_DIR STREQUAL binary_dir
   OR inside_repo)
  message(FATAL_ERROR
    "Use this standalone source root and a canonical external build directory.")
endif()

project(FlitzZipOriginalBlocksortResearch LANGUAGES CXX)

enable_testing()
set(stock_source "${CMAKE_CURRENT_LIST_DIR}/../../../src/core/rans_block.cpp")
set(stock_include "${CMAKE_CURRENT_LIST_DIR}/../../../src")

function(add_original_blocksort_test target source)
  add_executable("${target}" "${source}" ${ARGN})
  target_compile_features("${target}" PRIVATE cxx_std_20)
  set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF)
  target_include_directories("${target}" PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}" "${stock_include}")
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
  lexical_split_reference_tests.cpp "${stock_source}")
add_original_blocksort_test(blocksort_group_tests
  blocksort_group_tests.cpp "${stock_source}")
add_original_blocksort_test(rank_remap_group_tests
  rank_remap_group_tests.cpp "${stock_source}")
