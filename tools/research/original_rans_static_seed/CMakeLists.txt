cmake_minimum_required(VERSION 3.25)
# Only this separately invoked development root. Check canonical external
# build placement before project/compiler discovery (not CMake's own writes).
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR OR
   NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "Original rANS static seed must be top level")
endif()
get_filename_component(seed_source "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(seed_build "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
cmake_path(IS_PREFIX seed_source "${seed_build}" NORMALIZE build_below_source)
cmake_path(IS_PREFIX seed_build "${seed_source}" NORMALIZE source_below_build)
if(build_below_source OR source_below_build OR
   NOT seed_source STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT seed_build STREQUAL CMAKE_CURRENT_BINARY_DIR)
  message(FATAL_ERROR "Use a canonical separate external build directory")
endif()
project(FlitzZipOriginalRansStaticSeed LANGUAGES CXX)
enable_testing()
add_library(flitz_zip_original_rans STATIC
  rans_static_api.cpp rans_static_api.hpp)
target_compile_features(flitz_zip_original_rans PUBLIC cxx_std_20)
set_target_properties(flitz_zip_original_rans PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(flitz_zip_original_rans PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(flitz_zip_original_rans_contract rans_static_contract.cpp)
target_link_libraries(flitz_zip_original_rans_contract PRIVATE
  flitz_zip_original_rans)
add_executable(flitz_zip_original_rans_inverse_regression
  ../original_codec_reference/original_rans_inverse_tests.cpp)
target_compile_features(flitz_zip_original_rans_inverse_regression PRIVATE
  cxx_std_20)
foreach(target IN ITEMS
    flitz_zip_original_rans
    flitz_zip_original_rans_contract
    flitz_zip_original_rans_inverse_regression)
  set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /permissive-)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Unreviewed research C++ compiler")
  endif()
endforeach()
add_test(NAME original_rans_static_contract
  COMMAND flitz_zip_original_rans_contract)
add_test(NAME original_rans_inverse_regression
  COMMAND flitz_zip_original_rans_inverse_regression)
