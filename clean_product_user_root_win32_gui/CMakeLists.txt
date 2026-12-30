cmake_minimum_required(VERSION 3.25)
# Independent original read-only Windows engineering target, not a legacy
# product/default build, Store package, signing or native execution route.
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR OR
   NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "Clean Win32 read-only project must be top level")
endif()
get_filename_component(clean_win32_source
  "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(clean_win32_out "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
get_filename_component(clean_win32_repo "${clean_win32_source}/.." REALPATH)
get_filename_component(clean_win32_raw
  "${clean_win32_repo}/clean_product" REALPATH)
get_filename_component(clean_win32_shared
  "${clean_win32_repo}/clean_product_user_root" REALPATH)
get_filename_component(clean_win32_native
  "${clean_win32_repo}/clean_product_user_root_win32" REALPATH)
get_filename_component(clean_win32_include
  "${clean_win32_repo}/include" REALPATH)
cmake_path(IS_PREFIX clean_win32_repo "${clean_win32_out}" NORMALIZE below_repo)
cmake_path(IS_PREFIX clean_win32_out "${clean_win32_repo}" NORMALIZE above_repo)
if(below_repo OR above_repo OR
   NOT clean_win32_source STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT clean_win32_out STREQUAL CMAKE_CURRENT_BINARY_DIR OR
   NOT clean_win32_source STREQUAL
   "${clean_win32_repo}/clean_product_user_root_win32_gui" OR
   NOT clean_win32_raw STREQUAL "${clean_win32_repo}/clean_product" OR
   NOT clean_win32_shared STREQUAL
   "${clean_win32_repo}/clean_product_user_root" OR
   NOT clean_win32_native STREQUAL
   "${clean_win32_repo}/clean_product_user_root_win32" OR
   NOT clean_win32_include STREQUAL "${clean_win32_repo}/include")
  message(FATAL_ERROR "Use a separately admitted external build directory")
endif()

# The external engineering launcher must also prove a fresh empty cache,
# complete command line/environment, canonical ordinary NTFS role ownership,
# exact stock bodies and tool/module/loader closure before invoking CMake.
# These source guards are not a same-held file/loader identity assertion.
foreach(injection IN ITEMS
    CMAKE_TOOLCHAIN_FILE CMAKE_PROJECT_INCLUDE CMAKE_PROJECT_INCLUDE_BEFORE
    CMAKE_PROJECT_TOP_LEVEL_INCLUDES
    CMAKE_PROJECT_FlitzZipCleanReadOnlyGui_INCLUDE
    CMAKE_PROJECT_FlitzZipCleanReadOnlyGui_INCLUDE_BEFORE
    CMAKE_USER_MAKE_RULES_OVERRIDE CMAKE_USER_MAKE_RULES_OVERRIDE_CXX
    CMAKE_MODULE_PATH
    CMAKE_CXX_COMPILER_LAUNCHER CMAKE_CXX_LINKER_LAUNCHER
    CMAKE_CXX_COMPILER_ARG1
    CMAKE_SYSROOT CMAKE_SYSROOT_COMPILE CMAKE_SYSROOT_LINK
    CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES CMAKE_CXX_STANDARD_LIBRARIES
    CMAKE_PREFIX_PATH
    CMAKE_PROGRAM_PATH CMAKE_FIND_ROOT_PATH CMAKE_CXX_FLAGS_INIT
    CMAKE_EXE_LINKER_FLAGS_INIT CMAKE_CXX_FLAGS CMAKE_EXE_LINKER_FLAGS
    CMAKE_STATIC_LINKER_FLAGS CMAKE_STATIC_LINKER_FLAGS_INIT
    CMAKE_CXX_FLAGS_RELEASE
    CMAKE_CXX_FLAGS_RELEASE_INIT CMAKE_EXE_LINKER_FLAGS_RELEASE
    CMAKE_EXE_LINKER_FLAGS_RELEASE_INIT
    CMAKE_CXX_FLAGS_DEBUG CMAKE_EXE_LINKER_FLAGS_DEBUG
    CMAKE_CXX_FLAGS_RELWITHDEBINFO
    CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO CMAKE_CXX_FLAGS_MINSIZEREL
    CMAKE_EXE_LINKER_FLAGS_MINSIZEREL
    CMAKE_MSVC_RUNTIME_LIBRARY CMAKE_CXX_STANDARD CMAKE_CXX_EXTENSIONS
    CMAKE_CXX_STANDARD_REQUIRED CMAKE_CXX_COMPILER_ID CMAKE_CXX_COMPILER_VERSION
    CMAKE_CXX_COMPILER_WORKS CMAKE_CXX_COMPILER_FORCED
    CMAKE_TRY_COMPILE_TARGET_TYPE
    CMAKE_SYSTEM_NAME CMAKE_SYSTEM_PROCESSOR CMAKE_SYSTEM_VERSION
    CMAKE_SYSTEM_LIBRARY_PATH CMAKE_SYSTEM_PREFIX_PATH CMAKE_INSTALL_PREFIX
    CMAKE_BUILD_WITH_INSTALL_RPATH CMAKE_INSTALL_RPATH)
  if(NOT "${${injection}}" STREQUAL "")
    message(FATAL_ERROR
      "No supplied project or toolchain injection is admitted")
  endif()
endforeach()

option(FLITZZIP_BUILD_CLEAN_WIN32_READONLY_GUI
  "Build original independent read-only Windows engineering window" OFF)
if(NOT FLITZZIP_BUILD_CLEAN_WIN32_READONLY_GUI)
  # Literal project with no languages suppresses the implicit C/C++ project.
  # No SDK/compiler role discovery or engineering target on the OFF route.
  # The admitted CMake/Ninja startup may invoke Ninja --version and write
  # generic external cache metadata. OFF is not a zero-subprocess claim.
  project(FlitzZipCleanReadOnlyGui LANGUAGES NONE)
  return()
endif()

if(NOT CMAKE_HOST_WIN32 OR NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows" OR
   NOT CMAKE_GENERATOR STREQUAL "Ninja" OR
   NOT "${CMAKE_GENERATOR_PLATFORM}" STREQUAL "" OR
   NOT "${CMAKE_GENERATOR_TOOLSET}" STREQUAL "" OR
   NOT "${CMAKE_GENERATOR_INSTANCE}" STREQUAL "" OR
   NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR
   CMAKE_INTERPROCEDURAL_OPTIMIZATION)
  message(FATAL_ERROR
    "Select the exact independent Windows AMD64 MSVC Ninja engineering route")
endif()

# Fixed prior stock path hypothesis only; the separately authorized launcher
# must freshly prove exact current image, selected bodies, all header/module
# and CRT/loader/default-library dependencies, and process ownership.
set(_clean_win32_vc
  "C:/Program Files/Microsoft Visual Studio/18/Enterprise/VC/Tools/MSVC/\
14.52.37025")
set(_clean_win32_sdk "C:/Program Files (x86)/Windows Kits/10")
set(_clean_win32_vc_bin "${_clean_win32_vc}/bin/Hostx64/x64")
set(_clean_win32_sdk_bin "${_clean_win32_sdk}/bin/10.0.26100.0/x64")
set(_clean_win32_sdk_um "${_clean_win32_sdk}/Lib/10.0.26100.0/um/x64")
set(_clean_win32_sdk_include "${_clean_win32_sdk}/Include/10.0.26100.0")

# Require an admitted absolute, canonical, ordinary source or tool role.
function(clean_win32_require_ordinary path)
  if(NOT IS_ABSOLUTE "${path}")
    message(FATAL_ERROR
      "Explicit absolute admitted tool or source role required")
  endif()
  get_filename_component(canonical "${path}" REALPATH)
  if(NOT canonical STREQUAL path OR IS_SYMLINK "${path}" OR
     NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
    message(FATAL_ERROR "Exact canonical ordinary tool or source role required")
  endif()
endfunction()
# Require the explicit external tool variable to name the fixed role.
function(clean_win32_require_tool role expected)
  if(NOT "${${role}}" STREQUAL "${expected}")
    message(FATAL_ERROR "Explicit fixed tool path required")
  endif()
  clean_win32_require_ordinary("${${role}}")
endfunction()
clean_win32_require_tool(CMAKE_CXX_COMPILER "${_clean_win32_vc_bin}/cl.exe")
clean_win32_require_tool(CMAKE_LINKER "${_clean_win32_vc_bin}/link.exe")
clean_win32_require_tool(CMAKE_AR "${_clean_win32_vc_bin}/lib.exe")
clean_win32_require_tool(CMAKE_RC_COMPILER "${_clean_win32_sdk_bin}/rc.exe")
clean_win32_require_tool(CMAKE_MT "${_clean_win32_sdk_bin}/mt.exe")
clean_win32_require_ordinary("${CMAKE_COMMAND}")
clean_win32_require_ordinary("${CMAKE_MAKE_PROGRAM}")
get_filename_component(cmake_name "${CMAKE_COMMAND}" NAME)
get_filename_component(ninja_name "${CMAKE_MAKE_PROGRAM}" NAME)
if(NOT cmake_name STREQUAL "cmake.exe" OR NOT ninja_name STREQUAL "ninja.exe")
  message(FATAL_ERROR "Use the separately admitted CMake and Ninja roles")
endif()

# Verify one named repository role against its fixed byte extent and SHA.
function(clean_win32_require_exact_role relative extent digest)
  set(role_path "${clean_win32_repo}/${relative}")
  clean_win32_require_ordinary("${role_path}")
  file(SIZE "${role_path}" measured_extent)
  file(SHA256 "${role_path}" measured_digest)
  if(NOT measured_extent EQUAL extent OR NOT measured_digest STREQUAL digest)
    message(FATAL_ERROR "Source changed; requalification required")
  endif()
endfunction()
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_clean_cli.cpp"
  25431 "0c668e7b614c1ff6954c7c3d85bc9100fbb01950513aa46be97ee2e64d82e220")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_clean_cli.hpp"
  9659 "edb5d5fb68091f94f7d6ae178a7b989c67bfa85de7cbefe42b2e37e3d3df4d78")
clean_win32_require_exact_role(
  "clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp"
  17378 "e56e1b5e5c79715fd8a8b0d2d1d4260d5e8ff8099c33e6151c5ffcdbabafe364")
clean_win32_require_exact_role(
  "include/flitz/commerce/store_entitlement_adapter_r0.hpp"
  21682 "9a3429c9a15557f9643b93f1ef065f8bc5d687320cc8e8b6043e73172db268e8")
clean_win32_require_exact_role(
  "include/flitz/commerce/store_entitlement_gate.hpp"
  9792 "a277a302c9f098d17c30a29f9e0fe707131877703585a9814ee11ceb95547df4")
clean_win32_require_exact_role(
  "include/flitz/commerce/store_product_operation_policy_r0.hpp"
  5740 "9c010b1a02c31fbe31ebbc4d1527a4d5f612660a650a49ec486bd3edb3d40beb")
clean_win32_require_exact_role(
  "include/flitz/ui/standard_win32_shell_r0.hpp"
  24847 "f71683aa76af3ab619bdfa2a97c89c75f2f85939540b2dd56cf1f22e9f35623c")
clean_win32_require_exact_role(
  "clean_product/flzip_raw_multi.cpp"
  15362 "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1")
clean_win32_require_exact_role(
  "clean_product/flzip_raw_multi.hpp"
  2451 "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_archive_reader.cpp"
  30340 "d6acd7b31c0acf7b417276ed6f2dc264fead0086475f8b9daceb805881bc2de1")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_archive_reader.hpp"
  6279 "f9b9dae0cbfc765c3ed0a658ee31f3246ce3fde123a58217600115936fed32d8")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp"
  12929 "cf0f060cb3fb89b6a3aa975fc5b2bc18061efc19870f5fddff443c27dd7b07e4")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_records.cpp"
  30088 "91598c7cc44877643e1b31d22d90a17a11a79de6f1a8ac1745c7f56dd6a92570")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_records.hpp"
  10633 "5116ac22663b4fe6fc6e180b46d8c45066c3b46e77e7495f9253fd0b7d00133b")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot.cpp"
  29915 "054d8e92c730fdee7a6c445066166f6dafc5bb0f1b826078dcf8e8da84abebaf")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot.hpp"
  16277 "3f071a72e8c9c1d503b04a259d01a3445e767bd7c568dcd04f47a5478c8d104d")
clean_win32_require_exact_role(
  "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp"
  14635 "ffc930d164ddb8953a4d0b6d03f751fd0b2aca8d6c3c56c848d458a834b7854c")
clean_win32_require_exact_role(
  "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp"
  4167 "81d713d5f0094e4f42a261c8184cb008405f8d71ef453d135ff9f7dd6242204b")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_win32_records.cpp"
  11019 "d0796165a6359e3cfeec7b9099fc27d23f35c30c483af65cefdfa5831052ae8a")
clean_win32_require_exact_role(
  "clean_product_user_root/flzip_user_root_win32_records.hpp"
  2729 "835b58dc4266151ce3806c55b6e5d9ad67772733211bbfbc2d1b275644b2f256")

set(_clean_win32_include_dirs
  "${_clean_win32_vc}/include"
  "${_clean_win32_sdk_include}/ucrt"
  "${_clean_win32_sdk_include}/shared"
  "${_clean_win32_sdk_include}/um")
foreach(directory IN LISTS _clean_win32_include_dirs)
  get_filename_component(canonical "${directory}" REALPATH)
  if(NOT canonical STREQUAL directory OR IS_SYMLINK "${directory}" OR
     NOT IS_DIRECTORY "${directory}")
    message(FATAL_ERROR "Exact admitted include root required")
  endif()
endforeach()
set(_clean_win32_imports
  "${_clean_win32_sdk_um}/kernel32.lib"
  "${_clean_win32_sdk_um}/advapi32.lib"
  "${_clean_win32_sdk_um}/ntdll.lib"
  "${_clean_win32_sdk_um}/user32.lib"
  "${_clean_win32_sdk_um}/gdi32.lib")
foreach(library IN LISTS _clean_win32_imports)
  clean_win32_require_ordinary("${library}")
endforeach()

# These policies must be NEW before enabling an MSVC language. ON configure
# itself may invoke RC/MT/manifest and compiler identification/version/ABI
# or try-link probes. It requires prior distinct engineering tool, compile
# and link authorization including those exact admitted roles.
cmake_policy(SET CMP0091 NEW)
cmake_policy(SET CMP0092 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
project(FlitzZipCleanReadOnlyGui LANGUAGES NONE)
enable_language(CXX)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Windows" OR
   NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" OR
   NOT CMAKE_CXX_COMPILER_VERSION VERSION_EQUAL "19.52.37032.0" OR
   NOT MSVC_VERSION EQUAL 1952 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR
   NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$" OR
   CMAKE_CROSSCOMPILING OR CMAKE_CONFIGURATION_TYPES OR
   NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR
   CMAKE_INTERPROCEDURAL_OPTIMIZATION)
  message(FATAL_ERROR
    "Select the exact independently qualified AMD64 MSVC toolset")
endif()
clean_win32_require_tool(CMAKE_CXX_COMPILER "${_clean_win32_vc_bin}/cl.exe")
clean_win32_require_tool(CMAKE_LINKER "${_clean_win32_vc_bin}/link.exe")
clean_win32_require_tool(CMAKE_AR "${_clean_win32_vc_bin}/lib.exe")
clean_win32_require_tool(CMAKE_RC_COMPILER "${_clean_win32_sdk_bin}/rc.exe")
clean_win32_require_tool(CMAKE_MT "${_clean_win32_sdk_bin}/mt.exe")

# Exact eight first-party TUs; no other root graph, vendor, driver, runtime
# source, test injection, provider, or extraction/output implementation.
add_executable(FlitzZipCleanReadOnlyGui WIN32
  "${clean_win32_raw}/flzip_raw_multi.cpp"
  "${clean_win32_raw}/flzip_raw_multi.hpp"
  "${clean_win32_shared}/flzip_user_root_snapshot.cpp"
  "${clean_win32_shared}/flzip_user_root_snapshot.hpp"
  "${clean_win32_shared}/flzip_user_root_win32_records.cpp"
  "${clean_win32_shared}/flzip_user_root_win32_records.hpp"
  "${clean_win32_shared}/flzip_user_root_native_adapter_records.cpp"
  "${clean_win32_shared}/flzip_user_root_native_adapter_records.hpp"
  "${clean_win32_shared}/flzip_clean_cli.cpp"
  "${clean_win32_shared}/flzip_clean_cli.hpp"
  "${clean_win32_shared}/flzip_user_root_native_adapter_backend.hpp"
  "${clean_win32_shared}/flzip_user_root_archive_reader.cpp"
  "${clean_win32_shared}/flzip_user_root_archive_reader.hpp"
  "${clean_win32_native}/flzip_user_root_win32_archive_calls.cpp"
  "${clean_win32_native}/flzip_user_root_win32_archive_calls.hpp"
  "${clean_win32_include}/flitz/commerce/store_entitlement_adapter_r0.hpp"
  "${clean_win32_include}/flitz/commerce/store_entitlement_gate.hpp"
  "${clean_win32_include}/flitz/commerce/store_product_operation_policy_r0.hpp"
  "${clean_win32_include}/flitz/ui/standard_win32_shell_r0.hpp"
  flzip_clean_readonly_gui_main.cpp)
set_target_properties(FlitzZipCleanReadOnlyGui PROPERTIES
  OUTPUT_NAME "flitzzip-clean-readonly-gui"
  CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS OFF
  MSVC_RUNTIME_LIBRARY "MultiThreadedDLL"
  INTERPROCEDURAL_OPTIMIZATION FALSE)
target_include_directories(FlitzZipCleanReadOnlyGui PRIVATE
  "${clean_win32_raw}"
  "${clean_win32_shared}"
  "${clean_win32_source}"
  "${clean_win32_native}"
  "${clean_win32_include}"
  ${_clean_win32_include_dirs})
target_compile_definitions(FlitzZipCleanReadOnlyGui PRIVATE
  UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00
  NTDDI_VERSION=NTDDI_WIN11_GE)
target_compile_options(FlitzZipCleanReadOnlyGui PRIVATE
  /EHsc /permissive- /W4 /WX /utf-8 /X)
target_link_libraries(FlitzZipCleanReadOnlyGui PRIVATE ${_clean_win32_imports})
# CMake/MSVC defaults and CRT .drectve may introduce additional library
# roles. The separately authorized launcher must inspect the exact generated
# compile/link graph and admit those roles before execution. This source
# does not claim that only the five explicit libraries can be opened.
# A Ninja target may compile stale or missing objects: exact generated
# compile/link authority is required before launch, not merely a link label.
# Deliberately no enable_testing, add_test, installation or packaging rule.
