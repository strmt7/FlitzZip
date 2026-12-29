cmake_minimum_required(VERSION 3.25)
# Independent original development contract only. The existing clean product
# graph and legacy application root remain untouched. No native target.
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR OR
   NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "Clean archive-create contracts must be top level")
endif()
# CMake's Windows REALPATH is not physical held-directory identity. A native
# launcher with independently admitted source/output roots is still required.
if(CMAKE_HOST_WIN32)
  message(FATAL_ERROR "Clean archive-create Windows launcher not admitted")
endif()
get_filename_component(create_src "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(create_out "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
get_filename_component(create_repo "${create_src}/.." REALPATH)
get_filename_component(create_raw "${create_repo}/clean_product" REALPATH)
cmake_path(IS_PREFIX create_repo "${create_out}" NORMALIZE below_repo)
cmake_path(IS_PREFIX create_out "${create_repo}" NORMALIZE above_repo)
if(below_repo OR above_repo OR
   NOT create_src STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT create_out STREQUAL CMAKE_CURRENT_BINARY_DIR OR
   NOT create_raw STREQUAL "${create_repo}/clean_product")
  message(FATAL_ERROR "Use a separately admitted external build directory")
endif()
project(FlitzZipCleanArchiveCreate LANGUAGES CXX)
enable_testing()
add_library(flitzzip_clean_create_raw_multi STATIC
  "${create_raw}/flzip_raw_multi.cpp"
  "${create_raw}/flzip_raw_multi.hpp")
target_include_directories(flitzzip_clean_create_raw_multi PUBLIC
  "${create_raw}")
target_compile_features(flitzzip_clean_create_raw_multi PUBLIC cxx_std_20)
add_library(flitzzip_clean_create_controller STATIC
  flzip_raw_create.cpp flzip_raw_create.hpp flzip_raw_create_controller.hpp)
target_link_libraries(flitzzip_clean_create_controller PUBLIC
  flitzzip_clean_create_raw_multi)
target_include_directories(flitzzip_clean_create_controller PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(flitzzip_clean_create_contract flzip_raw_create_contract.cpp)
target_link_libraries(flitzzip_clean_create_contract PRIVATE
  flitzzip_clean_create_controller)
add_executable(flitzzip_clean_create_native_shape_contract
  flzip_raw_create_native_shape_contract.cpp flzip_raw_create_native_shape.hpp)
target_link_libraries(flitzzip_clean_create_native_shape_contract PRIVATE
  flitzzip_clean_create_controller)
add_executable(flitzzip_clean_create_win32_records_contract
  flzip_raw_create_win32_records_contract.cpp
  flzip_raw_create_win32_records.hpp)
target_link_libraries(flitzzip_clean_create_win32_records_contract PRIVATE
  flitzzip_clean_create_raw_multi)
add_executable(flitzzip_clean_create_win32_owner_policy_contract
  flzip_raw_create_win32_owner_policy_contract.cpp
  flzip_raw_create_win32_owner_policy.hpp)
target_link_libraries(flitzzip_clean_create_win32_owner_policy_contract PRIVATE
  flitzzip_clean_create_raw_multi)
# The Windows transport source and compile-only contract remain inert here.
# A separately admitted Windows /c-only recipe is required.
foreach(target IN ITEMS
    flitzzip_clean_create_raw_multi
    flitzzip_clean_create_controller
    flitzzip_clean_create_contract
    flitzzip_clean_create_native_shape_contract
    flitzzip_clean_create_win32_records_contract
    flitzzip_clean_create_win32_owner_policy_contract)
  set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
  if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Unreviewed clean archive-create compiler")
  endif()
endforeach()
add_test(NAME clean_archive_create_contract
  COMMAND flitzzip_clean_create_contract)
add_test(NAME clean_archive_create_native_shape_contract
  COMMAND flitzzip_clean_create_native_shape_contract)
add_test(NAME clean_archive_create_win32_records_contract
  COMMAND flitzzip_clean_create_win32_records_contract)
add_test(NAME clean_archive_create_win32_owner_policy_contract
  COMMAND flitzzip_clean_create_win32_owner_policy_contract)
