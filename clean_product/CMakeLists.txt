cmake_minimum_required(VERSION 3.25)
# Independent source-only target; the mature application root is not included.
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR OR
   NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "Independent FLZIP seed must be top level")
endif()
get_filename_component(clean_src "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(clean_out "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
cmake_path(IS_PREFIX clean_src "${clean_out}" NORMALIZE below_source)
cmake_path(IS_PREFIX clean_out "${clean_src}" NORMALIZE above_source)
if(below_source OR above_source OR
   NOT clean_src STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT clean_out STREQUAL CMAKE_CURRENT_BINARY_DIR)
  message(FATAL_ERROR "Use a canonical separate external build directory")
endif()
project(FlitzZipCleanRawV1 LANGUAGES CXX)
enable_testing()
add_library(flitzzip_clean_raw_v1 STATIC
  flzip_raw_core.cpp flzip_raw_core.hpp)
target_compile_features(flitzzip_clean_raw_v1 PUBLIC cxx_std_20)
target_include_directories(flitzzip_clean_raw_v1 PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(flitzzip_clean_raw_v1_contract flzip_raw_contract.cpp)
target_link_libraries(flitzzip_clean_raw_v1_contract PRIVATE
  flitzzip_clean_raw_v1)
add_executable(flitzzip_clean_raw_v3_cross_contract
  flzip_raw_cross_contract.cpp flzip_raw_v3_fixture_restore.hpp)
target_link_libraries(flitzzip_clean_raw_v3_cross_contract PRIVATE
  flitzzip_clean_raw_v1)
add_library(flitzzip_clean_raw_v1_multi STATIC
  flzip_raw_multi.cpp flzip_raw_multi.hpp)
target_compile_features(flitzzip_clean_raw_v1_multi PUBLIC cxx_std_20)
target_include_directories(flitzzip_clean_raw_v1_multi PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(flitzzip_clean_raw_v1_multi_contract
  flzip_raw_multi_contract.cpp)
target_link_libraries(flitzzip_clean_raw_v1_multi_contract PRIVATE
  flitzzip_clean_raw_v1_multi)
add_library(flitzzip_clean_raw_v1_extract STATIC
  flzip_raw_extract.cpp flzip_raw_extract.hpp flzip_raw_extract_controller.hpp)
target_link_libraries(flitzzip_clean_raw_v1_extract PUBLIC
  flitzzip_clean_raw_v1_multi)
add_executable(flitzzip_clean_raw_v1_extract_contract
  flzip_raw_extract_contract.cpp)
target_link_libraries(flitzzip_clean_raw_v1_extract_contract PRIVATE
  flitzzip_clean_raw_v1_extract)
add_executable(flitzzip_clean_raw_v1_native_tree_contract
  flzip_raw_extract_native_tree.hpp
  flzip_raw_extract_native_tree_contract.cpp)
target_link_libraries(flitzzip_clean_raw_v1_native_tree_contract PRIVATE
  flitzzip_clean_raw_v1_extract)
add_executable(flitzzip_clean_raw_directory_records_contract
  flzip_raw_extract_win32_directory_records.hpp
  flzip_raw_extract_win32_directory_records_contract.cpp)
target_link_libraries(flitzzip_clean_raw_directory_records_contract PRIVATE
  flitzzip_clean_raw_v1_extract)
# Explicit native compile/link probe only, not a default target or CTest.
if(WIN32 AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND
   CMAKE_GENERATOR_PLATFORM STREQUAL "x64")
  add_executable(flitzzip_clean_raw_win32_native_compile_contract
    EXCLUDE_FROM_ALL
    flzip_raw_extract_win32_transport.hpp
    flzip_raw_extract_win32_hosted_parent.hpp
    flzip_raw_extract_win32_hosted_fixture.cpp)
  target_link_libraries(flitzzip_clean_raw_win32_native_compile_contract
    PRIVATE flitzzip_clean_raw_v1_extract ntdll advapi32)
  target_compile_features(flitzzip_clean_raw_win32_native_compile_contract
    PRIVATE cxx_std_20)
  set_target_properties(flitzzip_clean_raw_win32_native_compile_contract
    PROPERTIES CXX_EXTENSIONS OFF)
  target_compile_definitions(flitzzip_clean_raw_win32_native_compile_contract
    PRIVATE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
  target_compile_options(flitzzip_clean_raw_win32_native_compile_contract
    PRIVATE /W4 /WX /permissive- /sdl)
endif()
foreach(target IN ITEMS
    flitzzip_clean_raw_v1
    flitzzip_clean_raw_v1_contract
    flitzzip_clean_raw_v3_cross_contract
    flitzzip_clean_raw_v1_multi
    flitzzip_clean_raw_v1_multi_contract
    flitzzip_clean_raw_v1_extract
    flitzzip_clean_raw_v1_extract_contract
    flitzzip_clean_raw_v1_native_tree_contract
    flitzzip_clean_raw_directory_records_contract)
  set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /permissive-)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Unreviewed C++ compiler")
  endif()
endforeach()
add_test(NAME clean_raw_v1_contract COMMAND flitzzip_clean_raw_v1_contract)
add_test(NAME clean_raw_v3_cross_contract
  COMMAND flitzzip_clean_raw_v3_cross_contract --neutral)
add_test(NAME clean_raw_v1_multi_contract
  COMMAND flitzzip_clean_raw_v1_multi_contract)
add_test(NAME clean_raw_v1_extract_contract
  COMMAND flitzzip_clean_raw_v1_extract_contract)
add_test(NAME clean_raw_v1_native_tree_contract
  COMMAND flitzzip_clean_raw_v1_native_tree_contract)
add_test(NAME clean_raw_directory_records_contract
  COMMAND flitzzip_clean_raw_directory_records_contract)
