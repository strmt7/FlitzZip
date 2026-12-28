cmake_minimum_required(VERSION 3.24)

# The previous private key cannot authorize a different graph in this tree.
if(DEFINED FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE)
  message(FATAL_ERROR
          "Previous WIM engineering cache key requires a fresh build directory")
endif()

# Remember pre-existing cache before project() can create configure artifacts.
set(_flitzzip_existing_cache FALSE)
if(EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt")
  set(_flitzzip_existing_cache TRUE)
endif()

project(
  FlitzZip
  VERSION 0.8.0
  LANGUAGES C CXX)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(FLITZZIP_ENABLE_HIP "Build AMD HIP acceleration backend" ON)
option(FLITZZIP_BUILD_GUI "Build native Windows GUI" ON)
option(FLITZZIP_BUILD_TESTS "Build C++ test binaries" ON)
option(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
       "Build the private bounded original classic WIM engineering candidate"
       OFF)
option(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
       "Enable the historical wimlib engineering route (not Store eligible)"
       ON)
option(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
       "Build private CPU-only Store baseline or explicit classic derivative"
       OFF)
option(
  FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE
  "Qualify the private Store candidate with bounded original classic WIM reads"
  OFF)
if(FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE
   AND (NOT FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
        OR NOT FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE))
  message(FATAL_ERROR
          "Original Store classic candidate requires both explicit profiles")
endif()
if(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE)
  if(FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE)
    set(_flitzzip_wim_graph_profile "original-store-classic-candidate")
  else()
    set(_flitzzip_wim_graph_profile "original-store-candidate")
  endif()
  if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING
     OR (FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE
         AND NOT FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE)
     OR FLITZZIP_ENABLE_HIP OR NOT FLITZZIP_BUILD_GUI
     OR NOT FLITZZIP_BUILD_TESTS OR NOT WIN32 OR NOT MSVC
     OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
     OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
     OR NOT CMAKE_GENERATOR_PLATFORM STREQUAL "x64")
    if(FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE)
      message(FATAL_ERROR
              "Original Store classic candidate requires Windows x64 MSVC, "
              "CPU, GUI, tests and explicit legacy WIM OFF")
    else()
      message(FATAL_ERROR
              "Original Store candidate requires Windows x64 MSVC, CPU, GUI, "
              "tests and explicit legacy/classic WIM OFF")
    endif()
  endif()
  if(_flitzzip_existing_cache
     AND NOT DEFINED _FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE)
    message(FATAL_ERROR
            "Original Store candidate requires a fresh build directory")
  endif()
  foreach(stale IN ITEMS
          wimlib-1.14.5-win64-runtime runtime-base.json CPackConfig.cmake
          CPackSourceConfig.cmake install_manifest.txt libwim-15.dll
          flitzzip-runtime-dependencies.json)
    if(EXISTS "${CMAKE_BINARY_DIR}/${stale}"
       OR IS_SYMLINK "${CMAKE_BINARY_DIR}/${stale}")
      message(FATAL_ERROR "Original Store candidate found stale artifacts")
    endif()
  endforeach()
  foreach(configuration IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
    foreach(stale IN ITEMS libwim-15.dll flitzzip-runtime-dependencies.json)
      if(EXISTS "${CMAKE_BINARY_DIR}/${configuration}/${stale}"
         OR IS_SYMLINK "${CMAKE_BINARY_DIR}/${configuration}/${stale}")
        message(FATAL_ERROR "Original Store candidate found stale artifacts")
      endif()
    endforeach()
  endforeach()
  # Stage A isolates and qualifies the source graph. It does not install.
  string(CONCAT _flitzzip_store_install_hold
         "message(FATAL_ERROR "
         "\"Original Store candidate stage A cannot install\")")
  install(CODE "${_flitzzip_store_install_hold}" ALL_COMPONENTS)
  unset(_flitzzip_store_install_hold)
elseif(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  set(_flitzzip_wim_graph_profile "legacy")
else()
  set(_flitzzip_wim_graph_profile "original-only")
  if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
     OR NOT CMAKE_GENERATOR_PLATFORM STREQUAL "x64"
     OR NOT FLITZZIP_BUILD_TESTS
     OR NOT FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE OR FLITZZIP_ENABLE_HIP)
    message(
      FATAL_ERROR
        "Original-only WIM engineering requires Windows x64 MSVC, CPU, "
        "native tests and the explicit classic candidate"
    )
  endif()
  if(_flitzzip_existing_cache
     AND NOT DEFINED _FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE)
    message(FATAL_ERROR
            "Original-only WIM engineering requires a fresh build directory")
  endif()
  # A previous graph or staged runtime cannot serve as original-only evidence.
  foreach(stale IN ITEMS
          wimlib-1.14.5-win64-runtime runtime-base.json CPackConfig.cmake
          CPackSourceConfig.cmake install_manifest.txt libwim-15.dll
          flitzzip-runtime-dependencies.json)
    if(EXISTS "${CMAKE_BINARY_DIR}/${stale}")
      message(FATAL_ERROR
              "Original-only WIM engineering found legacy package artifacts")
    endif()
  endforeach()
  foreach(configuration IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
    foreach(stale IN ITEMS libwim-15.dll flitzzip-runtime-dependencies.json)
      if(EXISTS "${CMAKE_BINARY_DIR}/${configuration}/${stale}")
        message(FATAL_ERROR
                "Original-only WIM engineering found legacy package artifacts")
      endif()
    endforeach()
  endforeach()
endif()
if(DEFINED _FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE
   AND NOT _FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE STREQUAL
       _flitzzip_wim_graph_profile)
  message(FATAL_ERROR
          "WIM graph profile cannot change in an existing build directory")
endif()
set(_FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE "${_flitzzip_wim_graph_profile}"
    CACHE INTERNAL "Configured WIM engineering graph identity")
if(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE)
  if(NOT WIN32 OR NOT FLITZZIP_BUILD_TESTS)
    message(FATAL_ERROR
            "The classic WIM candidate requires Windows and native tests")
  endif()
  # This is not a commercial package or a replacement for full WIM/ESD yet.
  install(CODE
          "message(FATAL_ERROR \"Classic WIM candidate builds cannot install\")"
          ALL_COMPONENTS)
endif()
option(FLITZZIP_BUILD_CPU_RESEARCH
       "Build non-installed CPU compression research probe" OFF)
set(FLITZZIP_HIP_COVERAGE_MANIFEST
    ""
    CACHE FILEPATH "Qualified development-only HIP profiling object manifest")
if(FLITZZIP_HIP_COVERAGE_MANIFEST)
  if(NOT FLITZZIP_ENABLE_HIP)
    message(FATAL_ERROR "Device coverage requires the real HIP backend")
  endif()
  # Instrumented development artifacts must never enter an installer or CPack.
  install(CODE "message(FATAL_ERROR \"HIP coverage builds cannot install\")"
          ALL_COMPONENTS)
endif()
option(FLITZZIP_BUILD_FUZZERS "Build libFuzzer targets for parser hardening"
       OFF)
if(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
   AND (FLITZZIP_BUILD_CPU_RESEARCH OR FLITZZIP_BUILD_FUZZERS
        OR FLITZZIP_HIP_COVERAGE_MANIFEST))
  message(FATAL_ERROR "Original Store candidate cannot include research, "
                      "fuzzing or HIP coverage targets")
endif()
set(FLITZZIP_HIP_ARCH
    "release"
    CACHE STRING "HIP gfx target, comma-separated targets, or release preset")
string(CONCAT FLITZZIP_VCVARS_VERSION_HELP
              "Optional MSVC toolset version used by hipcc on Windows; "
              "empty auto-selects a compatible installed toolset when possible")
set(FLITZZIP_VCVARS_VERSION
    ""
    CACHE STRING "${FLITZZIP_VCVARS_VERSION_HELP}")
set(FLITZZIP_PACKAGE_VERSION
    "${PROJECT_VERSION}"
    CACHE STRING
          "Display version used in package filenames and app diagnostics")
include(cmake/FlitzZipPackageVersion.cmake)
string(CONCAT FLITZZIP_MSI_INSTALL_SCOPE_HELP
              "WiX MSI install scope: perMachine installs under Program Files "
              "and requires elevation; perUser installs under LocalAppData")
set(FLITZZIP_MSI_INSTALL_SCOPE
    "perMachine"
    CACHE STRING "${FLITZZIP_MSI_INSTALL_SCOPE_HELP}")
set_property(CACHE FLITZZIP_MSI_INSTALL_SCOPE PROPERTY STRINGS perUser
                                                       perMachine)
if(NOT FLITZZIP_MSI_INSTALL_SCOPE STREQUAL "perUser"
   AND NOT FLITZZIP_MSI_INSTALL_SCOPE STREQUAL "perMachine")
  message(
    FATAL_ERROR "FLITZZIP_MSI_INSTALL_SCOPE must be perUser or perMachine.")
endif()
string(
  CONCAT FLITZZIP_MSI_PRODUCT_IDENTITY_HELP
         "Unique MSI package/build identity included in ProductCode "
         "derivation; release workflows set this to the GitHub run identity "
         "so same-version release replacements perform a major upgrade.")
set(FLITZZIP_MSI_PRODUCT_IDENTITY
    ""
    CACHE STRING "${FLITZZIP_MSI_PRODUCT_IDENTITY_HELP}")
if(NOT FLITZZIP_MSI_PRODUCT_IDENTITY)
  string(TIMESTAMP FLITZZIP_MSI_PRODUCT_IDENTITY "local-%Y%m%d%H%M%S" UTC)
endif()
if(NOT FLITZZIP_MSI_PRODUCT_IDENTITY MATCHES "^[A-Za-z0-9_.:-]+$")
  message(
    FATAL_ERROR
      "FLITZZIP_MSI_PRODUCT_IDENTITY must contain only letters, digits, "
      "underscore, dot, colon, or hyphen.")
endif()
set(FLITZZIP_WIX_UPGRADE_GUID "8E0D80F6-859D-4FE9-B082-F0D8048A8B57")
string(
  CONCAT FLITZZIP_WIX_PRODUCT_CODE_SEED "FlitzZip MSI ProductCode "
         "${FLITZZIP_PACKAGE_NUMERIC_VERSION} "
         "${FLITZZIP_MSI_INSTALL_SCOPE} " "${FLITZZIP_MSI_PRODUCT_IDENTITY}")
string(SHA256 FLITZZIP_WIX_PRODUCT_CODE_HASH
              "${FLITZZIP_WIX_UPGRADE_GUID}|${FLITZZIP_WIX_PRODUCT_CODE_SEED}")
string(SUBSTRING "${FLITZZIP_WIX_PRODUCT_CODE_HASH}" 0 8
                 FLITZZIP_WIX_PRODUCT_GUID_A)
string(SUBSTRING "${FLITZZIP_WIX_PRODUCT_CODE_HASH}" 8 4
                 FLITZZIP_WIX_PRODUCT_GUID_B)
string(SUBSTRING "${FLITZZIP_WIX_PRODUCT_CODE_HASH}" 12 4
                 FLITZZIP_WIX_PRODUCT_GUID_C)
string(SUBSTRING "${FLITZZIP_WIX_PRODUCT_CODE_HASH}" 16 4
                 FLITZZIP_WIX_PRODUCT_GUID_D)
string(SUBSTRING "${FLITZZIP_WIX_PRODUCT_CODE_HASH}" 20 12
                 FLITZZIP_WIX_PRODUCT_GUID_E)
string(CONCAT FLITZZIP_WIX_PRODUCT_GUID "${FLITZZIP_WIX_PRODUCT_GUID_A}-"
              "${FLITZZIP_WIX_PRODUCT_GUID_B}-${FLITZZIP_WIX_PRODUCT_GUID_C}-"
              "${FLITZZIP_WIX_PRODUCT_GUID_D}-${FLITZZIP_WIX_PRODUCT_GUID_E}")
string(TOUPPER "${FLITZZIP_WIX_PRODUCT_GUID}" FLITZZIP_WIX_PRODUCT_GUID)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The active immutable LZ4 source and proof bytes are part of the build
# boundary. A cached configure must not retain an altered source receipt.
set(_flitzzip_lz4_paths
    third_party/lz4/lz4.c
    third_party/lz4/lz4.h
    third_party/lz4/LICENSE
    third_party/lz4/upstream.json
    third_party/upstream/lz4/1.12.0/git-origin.json
    third_party/upstream/lz4/1.12.0/git-commit.raw
    third_party/upstream/lz4/1.12.0/git-tree-listing.json)
set(_flitzzip_lz4_pins
    65cbd7c7c6f5a5748ddd11696e3951c5b0552bea1487d716e330b04e3f9d55cd
    b91d321af29c09be42637a36eaecd84b23b29f7228ba063b88ef6bf1c1937e06
    8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c
    c5ada3ba46ab0c8b955120b395a2feec37f0c670443967ae036d2fbc1a4e81d8
    a80c96ed09fe38d905c63ed8e7c5689dc45fa0b1d05d94cd86e86bec9ed9dee4
    7a94b65d36101640e26b5fba02b06d00236773c162cfb631f8da07c9b954fd02
    7d43b123380ccb1df5a859499ac628613e42b82f8bc06bf7b9cedbb88261b1f6)
foreach(lz4_path _lz4_pin IN ZIP_LISTS _flitzzip_lz4_paths _flitzzip_lz4_pins)
  set(_lz4_source "${CMAKE_CURRENT_SOURCE_DIR}/${lz4_path}")
  if(NOT EXISTS "${_lz4_source}" OR IS_DIRECTORY "${_lz4_source}" OR
     IS_SYMLINK "${_lz4_source}")
    message(FATAL_ERROR "Pinned LZ4 source or proof is not an ordinary file")
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                                          "${_lz4_source}")
  file(SHA256 "${_lz4_source}" _lz4_observed)
  if(NOT "${_lz4_observed}" STREQUAL "${_lz4_pin}")
    message(FATAL_ERROR "Pinned LZ4 source or proof differs")
  endif()
endforeach()
unset(_flitzzip_lz4_paths)
unset(_flitzzip_lz4_pins)

add_library(lz4 STATIC third_party/lz4/lz4.c)
target_include_directories(lz4 PUBLIC third_party/lz4)

# Share the raw Deflate decoder between miniz and the 7z SDK.
add_library(miniz_inflate STATIC third_party/miniz/miniz_tinfl.c)
target_include_directories(miniz_inflate PUBLIC third_party/miniz)
target_compile_definitions(miniz_inflate PRIVATE _CRT_SECURE_NO_WARNINGS)

add_library(
  miniz STATIC src/core/miniz_checksum.cpp third_party/miniz/miniz.c
               third_party/miniz/miniz_tdef.c third_party/miniz/miniz_zip.c)
target_include_directories(miniz PUBLIC third_party/miniz)
target_include_directories(miniz PRIVATE src)
target_link_libraries(miniz PRIVATE flitzzip_checksum miniz_inflate)
target_compile_definitions(
  miniz
  PRIVATE _CRT_SECURE_NO_WARNINGS USE_EXTERNAL_MZCRC
          MZ_ZIP_MAX_READER_FILES=250000U
          MZ_ZIP_MAX_READER_METADATA_SIZE=268435456ULL)

add_library(
  bzip2 STATIC
  third_party/bzip2/blocksort.c
  third_party/bzip2/bz_internal_error.c
  third_party/bzip2/bzlib.c
  third_party/bzip2/compress.c
  third_party/bzip2/crctable.c
  third_party/bzip2/decompress.c
  third_party/bzip2/huffman.c
  third_party/bzip2/randtable.c)
target_include_directories(bzip2 PUBLIC third_party/bzip2)
target_compile_definitions(bzip2 PUBLIC BZ_NO_STDIO)
target_compile_definitions(bzip2 PRIVATE _CRT_SECURE_NO_WARNINGS)

add_library(
  xz_embedded STATIC
  third_party/xz_embedded/linux/lib/xz/xz_crc32.c
  third_party/xz_embedded/linux/lib/xz/xz_crc64.c
  third_party/xz_embedded/linux/lib/xz/xz_dec_lzma2.c
  third_party/xz_embedded/linux/lib/xz/xz_dec_stream.c)
target_include_directories(
  xz_embedded
  PUBLIC third_party/xz_embedded/linux/include/linux
         third_party/xz_embedded/userspace
  PRIVATE third_party/xz_embedded/linux/lib/xz)
target_compile_definitions(xz_embedded PRIVATE XZ_DEC_DYNALLOC
                                               _CRT_SECURE_NO_WARNINGS)

add_library(
  lzma_sdk_7z STATIC
  third_party/lzma_sdk/C/7zArcIn.c
  third_party/lzma_sdk/C/7zBuf.c
  third_party/lzma_sdk/C/7zBuf2.c
  third_party/lzma_sdk/C/7zCrc.c
  third_party/lzma_sdk/C/7zCrcOpt.c
  third_party/lzma_sdk/C/7zDec.c
  third_party/lzma_sdk/C/7zStream.c
  third_party/lzma_sdk/C/Bcj2.c
  third_party/lzma_sdk/C/Bra.c
  third_party/lzma_sdk/C/Bra86.c
  third_party/lzma_sdk/C/BraIA64.c
  third_party/lzma_sdk/C/CpuArch.c
  third_party/lzma_sdk/C/CpuArchByteAccess.cpp
  third_party/lzma_sdk/C/Delta.c
  third_party/lzma_sdk/C/Lzma2Dec.c
  third_party/lzma_sdk/C/LzmaDec.c
  third_party/lzma_sdk/C/Ppmd7.c
  third_party/lzma_sdk/C/Ppmd7Dec.c)
target_include_directories(lzma_sdk_7z PUBLIC third_party/lzma_sdk/C)
target_link_libraries(lzma_sdk_7z PRIVATE miniz_inflate)
target_compile_features(lzma_sdk_7z PRIVATE cxx_std_20)
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC" AND CMAKE_CXX_COMPILER_ID STREQUAL
                                           "MSVC")
  include(CheckIPOSupported)
  check_ipo_supported(
    RESULT sdk_wire_ipo_supported
    OUTPUT sdk_wire_ipo_error
    LANGUAGES C CXX)
  if(NOT sdk_wire_ipo_supported)
    message(FATAL_ERROR "SDK wire access requires IPO: ${sdk_wire_ipo_error}")
  endif()
  set_property(TARGET lzma_sdk_7z PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE
                                           TRUE)
  # The C bridge requires IPO; tell consumers before linking so MSVC does not
  # discover /GL inputs and restart the link. Release already disables ordinary
  # incremental linking, and this preserves the same optimized output contract.
  target_link_options(lzma_sdk_7z INTERFACE "$<$<CONFIG:Release>:/LTCG>")
endif()
target_compile_definitions(lzma_sdk_7z PUBLIC Z7_EXTRACT_ONLY Z7_PPMD_SUPPORT)
target_compile_definitions(lzma_sdk_7z PRIVATE _CRT_SECURE_NO_WARNINGS)
if(MSVC)
  target_compile_options(lzma_sdk_7z PRIVATE /wd4244 /wd4267 /wd4334)
else()
  target_compile_options(lzma_sdk_7z PRIVATE -Wno-conversion
                                             -Wno-sign-conversion)
endif()

include(cmake/NativeSdkEncoders.cmake)
flitzzip_add_native_sdk_encoders()

add_library(flitzzip_checksum STATIC src/core/checksum.cpp)
target_include_directories(flitzzip_checksum PUBLIC src)
target_link_libraries(flitzzip_checksum PRIVATE lzma_sdk_7z)
if(MSVC)
  target_compile_options(flitzzip_checksum PRIVATE /W4 /permissive- /EHsc)
else()
  target_compile_options(flitzzip_checksum PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(
  lhasa STATIC
  third_party/lhasa/lib/crc16.c
  third_party/lhasa/lib/ext_header.c
  third_party/lhasa/lib/lha_decoder.c
  third_party/lhasa/lib/lha_endian.c
  third_party/lhasa/lib/lha_file_header.c
  third_party/lhasa/lib/lha_input_stream.c
  third_party/lhasa/lib/lha_basic_reader.c
  third_party/lhasa/lib/lha_reader.c
  third_party/lhasa/lib/macbinary.c
  third_party/lhasa/lib/null_decoder.c
  third_party/lhasa/lib/lh1_decoder.c
  third_party/lhasa/lib/lh5_decoder.c
  third_party/lhasa/lib/lh6_decoder.c
  third_party/lhasa/lib/lh7_decoder.c
  third_party/lhasa/lib/lhx_decoder.c
  third_party/lhasa/lib/lk7_decoder.c
  third_party/lhasa/lib/lz5_decoder.c
  third_party/lhasa/lib/lzs_decoder.c
  third_party/lhasa/lib/pm1_decoder.c
  third_party/lhasa/lib/pm2_decoder.c)
target_include_directories(
  lhasa
  PUBLIC third_party/lhasa/lib/public
  PRIVATE third_party/lhasa/lib)
target_compile_definitions(lhasa PRIVATE _CRT_SECURE_NO_WARNINGS)
if(MSVC)
  target_compile_options(lhasa PRIVATE /wd4244 /wd4267)
else()
  target_compile_options(lhasa PRIVATE -Wno-conversion -Wno-sign-conversion)
endif()

set(FLITZZIP_UPSTREAM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/upstream")
set(FLITZZIP_ZSTD_RUNTIME_PACKAGE_DIR "${FLITZZIP_UPSTREAM_DIR}/zstd/v1.5.7")
set(FLITZZIP_ZSTD_RUNTIME_PACKAGE_NAME "zstd-v1.5.7.zip")
set(FLITZZIP_ZSTD_RUNTIME_PACKAGE
    "${FLITZZIP_ZSTD_RUNTIME_PACKAGE_DIR}/${FLITZZIP_ZSTD_RUNTIME_PACKAGE_NAME}"
)
set(FLITZZIP_ZSTD_RUNTIME_PACKAGE_SHA256
    "7897bc5d620580d9b7cd3539c44b59d78f3657d33663fe97a145e07b4ebd69a4")
set(FLITZZIP_ZSTD_RUNTIME_EXTRACT_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/zstd-v1.5.7-source")
set(FLITZZIP_ZSTD_RUNTIME_SOURCE_DIR
    "${FLITZZIP_ZSTD_RUNTIME_EXTRACT_DIR}/zstd-1.5.7")
if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  set(FLITZZIP_WIMLIB_RUNTIME_PACKAGE_DIR
      "${FLITZZIP_UPSTREAM_DIR}/wimlib/1.14.5")
  set(FLITZZIP_WIMLIB_RUNTIME_PACKAGE_NAME
      "wimlib-1.14.5-windows-x86_64-bin.zip")
  string(CONCAT FLITZZIP_WIMLIB_RUNTIME_PACKAGE
                "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE_DIR}/"
                "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE_NAME}")
  set(FLITZZIP_WIMLIB_RUNTIME_PACKAGE_SHA256
      "2f446d6fa3866582175f1a22a7be198eeee0aec7aba5b4e04ad25c99eae2d265")
  set(FLITZZIP_WIMLIB_RUNTIME_DLL_SHA256
      "ba853ee1e3fc5f5798581f02e8e066ba07a0a2375f0bf444fe981431fd508495")
  set(FLITZZIP_WIMLIB_RUNTIME_EXTRACT_DIR
      "${CMAKE_CURRENT_BINARY_DIR}/wimlib-1.14.5-win64-runtime")
  set(FLITZZIP_WIMLIB_RUNTIME_DLL
      "${FLITZZIP_WIMLIB_RUNTIME_EXTRACT_DIR}/libwim-15.dll")
endif()
if(WIN32)
  if(NOT EXISTS "${FLITZZIP_ZSTD_RUNTIME_PACKAGE}")
    message(FATAL_ERROR "Bundled Zstandard runtime package is missing: "
                        "${FLITZZIP_ZSTD_RUNTIME_PACKAGE}")
  endif()
  file(SHA256 "${FLITZZIP_ZSTD_RUNTIME_PACKAGE}"
       FLITZZIP_ZSTD_RUNTIME_PACKAGE_ACTUAL_SHA256)
  if(NOT FLITZZIP_ZSTD_RUNTIME_PACKAGE_ACTUAL_SHA256 STREQUAL
     FLITZZIP_ZSTD_RUNTIME_PACKAGE_SHA256)
    message(FATAL_ERROR "Bundled Zstandard runtime package checksum mismatch: "
                        "${FLITZZIP_ZSTD_RUNTIME_PACKAGE}")
  endif()
  set(FLITZZIP_ZSTD_RUNTIME_CMAKE
      "${FLITZZIP_ZSTD_RUNTIME_SOURCE_DIR}/build/cmake/CMakeLists.txt")
  if(NOT EXISTS "${FLITZZIP_ZSTD_RUNTIME_CMAKE}")
    file(MAKE_DIRECTORY "${FLITZZIP_ZSTD_RUNTIME_EXTRACT_DIR}")
    execute_process(
      COMMAND "${CMAKE_COMMAND}" -E tar xf "${FLITZZIP_ZSTD_RUNTIME_PACKAGE}"
      WORKING_DIRECTORY "${FLITZZIP_ZSTD_RUNTIME_EXTRACT_DIR}"
      RESULT_VARIABLE FLITZZIP_ZSTD_RUNTIME_EXTRACT_RESULT)
    if(NOT FLITZZIP_ZSTD_RUNTIME_EXTRACT_RESULT EQUAL 0)
      message(
        FATAL_ERROR "Failed to extract bundled Zstandard runtime package: "
                    "${FLITZZIP_ZSTD_RUNTIME_PACKAGE}")
    endif()
  endif()
  if(NOT EXISTS "${FLITZZIP_ZSTD_RUNTIME_CMAKE}")
    message(
      FATAL_ERROR "Pinned Zstandard source was not found after extraction: "
                  "${FLITZZIP_ZSTD_RUNTIME_SOURCE_DIR}")
  endif()
  include(cmake/PatchZstdLegacy.cmake)
  flitzzip_patch_zstd_legacy("${FLITZZIP_ZSTD_RUNTIME_SOURCE_DIR}")
  include(cmake/ZstdLibrary.cmake)
  flitzzip_add_zstd_library("${FLITZZIP_ZSTD_RUNTIME_SOURCE_DIR}")
  set(FLITZZIP_ZSTD_RUNTIME_DLL "$<TARGET_FILE:libzstd_shared>")
  set(FLITZZIP_ZSTD_RUNTIME_HASH_DIR
      "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
  set(FLITZZIP_ZSTD_RUNTIME_HASH_HEADER
      "${FLITZZIP_ZSTD_RUNTIME_HASH_DIR}/zstd_runtime_identity.hpp")
  add_custom_command(
    OUTPUT "${FLITZZIP_ZSTD_RUNTIME_HASH_HEADER}"
    COMMAND
      "${CMAKE_COMMAND}" "-DRUNTIME_DLL=${FLITZZIP_ZSTD_RUNTIME_DLL}"
      "-DOUTPUT_HEADER=${FLITZZIP_ZSTD_RUNTIME_HASH_HEADER}" -P
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WriteRuntimeIdentity.cmake"
    DEPENDS libzstd_shared
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WriteRuntimeIdentity.cmake"
    COMMENT "Embedding the built Zstandard runtime identity"
    VERBATIM)
  add_custom_target(
    flitzzip_zstd_runtime_identity
    DEPENDS "${FLITZZIP_ZSTD_RUNTIME_HASH_HEADER}"
    COMMENT "Preparing Zstandard runtime identity")
  if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
    if(NOT EXISTS "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE}")
      message(FATAL_ERROR "Bundled wimlib runtime package is missing: "
                          "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE}")
    endif()
    file(SHA256 "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE}"
         FLITZZIP_WIMLIB_RUNTIME_PACKAGE_ACTUAL_SHA256)
    if(NOT FLITZZIP_WIMLIB_RUNTIME_PACKAGE_ACTUAL_SHA256 STREQUAL
       FLITZZIP_WIMLIB_RUNTIME_PACKAGE_SHA256)
      message(FATAL_ERROR "Bundled wimlib runtime package checksum mismatch: "
                          "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE}")
    endif()
    if(NOT EXISTS "${FLITZZIP_WIMLIB_RUNTIME_DLL}")
      file(MAKE_DIRECTORY "${FLITZZIP_WIMLIB_RUNTIME_EXTRACT_DIR}")
      execute_process(
        COMMAND "${CMAKE_COMMAND}" -E tar xf
                "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE}"
        WORKING_DIRECTORY "${FLITZZIP_WIMLIB_RUNTIME_EXTRACT_DIR}"
        RESULT_VARIABLE FLITZZIP_WIMLIB_RUNTIME_EXTRACT_RESULT)
      if(NOT FLITZZIP_WIMLIB_RUNTIME_EXTRACT_RESULT EQUAL 0)
        message(FATAL_ERROR "Failed to extract bundled wimlib runtime package: "
                            "${FLITZZIP_WIMLIB_RUNTIME_PACKAGE}")
      endif()
    endif()
    if(NOT EXISTS "${FLITZZIP_WIMLIB_RUNTIME_DLL}")
      message(
        FATAL_ERROR
          "Bundled wimlib runtime DLL was not found after extraction: "
                    "${FLITZZIP_WIMLIB_RUNTIME_DLL}")
    endif()
    file(SHA256 "${FLITZZIP_WIMLIB_RUNTIME_DLL}"
         FLITZZIP_WIMLIB_RUNTIME_DLL_ACTUAL_SHA256)
    if(NOT FLITZZIP_WIMLIB_RUNTIME_DLL_ACTUAL_SHA256 STREQUAL
       FLITZZIP_WIMLIB_RUNTIME_DLL_SHA256)
      message(FATAL_ERROR "Bundled wimlib runtime DLL checksum mismatch: "
                          "${FLITZZIP_WIMLIB_RUNTIME_DLL}")
    endif()
  endif()
endif()

# Purpose: Copy the pinned runtime; target_name names a built executable.
# Outputs: Installs its matching DLL beside the executable after linking.
function(flitzzip_copy_zstd_runtime target_name)
  if(WIN32)
    add_custom_command(
      TARGET "${target_name}"
      POST_BUILD
      COMMAND
        "${CMAKE_COMMAND}" -E copy_if_different "${FLITZZIP_ZSTD_RUNTIME_DLL}"
        "$<TARGET_FILE_DIR:${target_name}>/libzstd.dll"
      COMMENT "Copying pinned Zstandard runtime for ${target_name}"
      VERBATIM)
  endif()
endfunction()

# Copy the pinned wimlib runtime DLL beside a built FlitzZip target.
function(flitzzip_copy_wimlib_runtime target_name)
  if(WIN32 AND FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
    add_custom_command(
      TARGET "${target_name}"
      POST_BUILD
      COMMAND
        "${CMAKE_COMMAND}" -E copy_if_different "${FLITZZIP_WIMLIB_RUNTIME_DLL}"
        "$<TARGET_FILE_DIR:${target_name}>/libwim-15.dll"
      COMMENT "Copying pinned wimlib runtime for ${target_name}"
      VERBATIM)
  endif()
endfunction()

set(_flitzzip_wim_adapter_source src/wim/wim_adapter.cpp)
if(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE
   AND NOT FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE)
  set(_flitzzip_wim_adapter_source src/wim/wim_store_unavailable.cpp)
endif()
add_library(
  flitzzip_core STATIC
  src/ar/ar_adapter.cpp
  src/arc/arc_adapter.cpp
  src/arj/arj_adapter.cpp
  src/base64/base64_adapter.cpp
  src/bzip2/bzip2_adapter.cpp
  src/bzip2/bzip2_stream.cpp
  src/cab/cab_adapter.cpp
  src/cab/cab_format.cpp
  src/core/archive.cpp
  src/core/decoded_chunk.cpp
  src/core/archive_encode_batch.cpp
  src/core/archive_format.cpp
  src/core/archive_inspection.cpp
  src/core/archive_operations.cpp
  src/core/archive_blocks.cpp
  src/core/structured/structured_codec.cpp
  src/core/structured/structured_memory.cpp
  src/core/structured/numeric_transform.cpp
  src/core/structured/lag16.cpp
  src/core/structured/numeric_decimal.cpp
  src/core/structured/literal_columns.cpp
  src/core/structured/literal_codec.cpp
  src/core/structured/palette_codec.cpp
  src/core/structured/marker_codec.cpp
  src/core/rans_block.cpp
  src/core/archive_index.cpp
  src/core/archive_history_index.cpp
  src/core/archive_history_decode.cpp
  src/core/archive_history_encode.cpp
  src/core/archive_index_codec.cpp
  src/core/archive_index_lanes.cpp
  src/core/defender_scan.cpp
  src/core/file_manifest.cpp
  src/core/file_publish.cpp
  src/core/windows_directory.cpp
  src/core/integrity.cpp
  src/core/host_memory_budget.cpp
  src/core/path_safety.cpp
  src/core/archive_name_encoding.cpp
  src/core/progress.cpp
  src/core/resource_usage.cpp
  src/core/trusted_runtime.cpp
  src/cpio/cpio_adapter.cpp
  src/gzip/gzip_adapter.cpp
  src/gzip/gzip_stream.cpp
  src/gpu/gpu_codec.cpp
  src/gpu/dictionary_matcher.cpp
  src/gpu/hip_device.cpp
  src/hqx/hqx_adapter.cpp
  src/iso/iso_adapter.cpp
  src/lha/lha_adapter.cpp
  src/lzip/lzip_adapter.cpp
  src/lzip/lzip_stream.cpp
  src/lzma/lzma_adapter.cpp
  src/macbinary/macbinary_adapter.cpp
  src/rpm/rpm_adapter.cpp
  src/rpm/rpm_format.cpp
  src/sevenzip/sevenzip_adapter.cpp
  src/tar/tar_adapter.cpp
  src/unix_compress/unix_compress_adapter.cpp
  src/uue/uue_adapter.cpp
  ${_flitzzip_wim_adapter_source}
  src/xar/xar_adapter.cpp
  src/xxe/xxe_adapter.cpp
  src/xz/xz_adapter.cpp
  src/xz/xz_stream.cpp
  src/zstd/zstd_adapter.cpp
  src/zstd/zstd_runtime.cpp
  src/zstd/zstd_prefix_codec.cpp
  src/zstd/zstd_stream.cpp
  src/zip/zip_adapter.cpp)

target_include_directories(
  flitzzip_core
  PUBLIC src third_party/miniz third_party/bzip2 third_party/lzma_sdk/C
         third_party/lhasa/lib/public)
if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  target_include_directories(flitzzip_core PUBLIC third_party/wimlib)
endif()
target_link_libraries(
  flitzzip_core
  PUBLIC flitzzip_checksum
         flitzzip_native_sdk_encoders
         miniz
         bzip2
         xz_embedded
         lzma_sdk_7z
         lz4
         lhasa)
target_compile_definitions(
  flitzzip_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS
                       FLITZZIP_VERSION="${FLITZZIP_PACKAGE_VERSION}")
if(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE)
  target_compile_definitions(
    flitzzip_core PUBLIC FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE=1)
else()
  target_compile_definitions(
    flitzzip_core PUBLIC FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE=0)
endif()
if(FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE)
  target_compile_definitions(
    flitzzip_core PUBLIC FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE=1)
endif()
if(FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE)
  target_compile_definitions(
    flitzzip_core PUBLIC FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE=1
                   PRIVATE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
else()
  target_compile_definitions(
    flitzzip_core PUBLIC FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE=0)
endif()
if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  set(_wimlib_hash "${FLITZZIP_WIMLIB_RUNTIME_DLL_SHA256}")
  target_compile_definitions(
    flitzzip_core PUBLIC FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING=1
                   PRIVATE
                     FLITZZIP_WIMLIB_RUNTIME_DLL_SHA256="${_wimlib_hash}")
else()
  target_compile_definitions(
    flitzzip_core PUBLIC FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING=0)
endif()
if(WIN32)
  add_dependencies(flitzzip_core flitzzip_zstd_runtime_identity)
  # The bounded high-effort estimate uses the exact pinned experimental C ABI.
  set_property(
    SOURCE src/zstd/zstd_runtime.cpp
    APPEND
    PROPERTY INCLUDE_DIRECTORIES "${FLITZZIP_ZSTD_LIBRARY_DIR}")
  target_include_directories(
    flitzzip_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
else()
  target_compile_definitions(flitzzip_core
                             PRIVATE FLITZZIP_ZSTD_RUNTIME_DLL_SHA256="")
endif()
target_compile_definitions(flitzzip_core PRIVATE XZ_DEC_CONCATENATED
                                                 XZ_USE_CRC64)

if(MSVC)
  target_compile_options(flitzzip_core PRIVATE /W4 /permissive- /EHsc /wd4201)
else()
  target_compile_options(flitzzip_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(FLITZZIP_ENABLE_HIP)
  if(NOT WIN32)
    message(
      FATAL_ERROR "This project currently wires HIP through the Windows ROCm "
                  "toolchain only.")
  endif()
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ResolveHipArchitecture.cmake")
  flitzzip_resolve_hip_architecture(FLITZZIP_HIP_ARCH "${FLITZZIP_HIP_ARCH}")
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/tools/rocm-sdk-lock.json"
       FLITZZIP_ROCM_LOCK)
  string(JSON FLITZZIP_ROCM_REQUIRED_VERSION GET "${FLITZZIP_ROCM_LOCK}"
         version)
  set(FLITZZIP_HIP_PATH
      "$ENV{HIP_PATH}"
      CACHE PATH "Complete pinned ROCm Core SDK installation path")
  set(FLITZZIP_ROCM_MANIFEST
      "${FLITZZIP_HIP_PATH}/share/therock/therock_manifest.json")
  if(NOT EXISTS "${FLITZZIP_ROCM_MANIFEST}")
    message(
      FATAL_ERROR "The complete pinned ROCm Core SDK manifest is required.")
  endif()
  file(READ "${FLITZZIP_ROCM_MANIFEST}" FLITZZIP_ROCM_METADATA LIMIT 1048576)
  string(
    JSON
    FLITZZIP_ROCM_VERSION
    ERROR_VARIABLE
    FLITZZIP_ROCM_VERSION_ERROR
    GET
    "${FLITZZIP_ROCM_METADATA}"
    rocm_version)
  if(FLITZZIP_ROCM_VERSION_ERROR OR NOT FLITZZIP_ROCM_VERSION STREQUAL
                                    FLITZZIP_ROCM_REQUIRED_VERSION)
    message(
      FATAL_ERROR
        "This build requires ROCm Core SDK ${FLITZZIP_ROCM_REQUIRED_VERSION}.")
  endif()
  set(FLITZZIP_HIPCC "${FLITZZIP_HIP_PATH}/bin/hipcc.exe")
  set(FLITZZIP_HIP_LIB "${FLITZZIP_HIP_PATH}/lib/amdhip64.lib")
  if(NOT EXISTS "${FLITZZIP_HIPCC}")
    message(FATAL_ERROR "hipcc.exe not found at ${FLITZZIP_HIPCC}")
  endif()
  if(NOT EXISTS "${FLITZZIP_HIP_LIB}")
    message(FATAL_ERROR "amdhip64.lib not found at ${FLITZZIP_HIP_LIB}")
  endif()
  file(GLOB FLITZZIP_HIP_RUNTIME_DLL_CANDIDATES
       "${FLITZZIP_HIP_PATH}/bin/amdhip64*.dll")
  list(LENGTH FLITZZIP_HIP_RUNTIME_DLL_CANDIDATES
       FLITZZIP_HIP_RUNTIME_DLL_COUNT)
  if(NOT FLITZZIP_HIP_RUNTIME_DLL_COUNT EQUAL 1)
    message(
      FATAL_ERROR
        "Expected exactly one amdhip64 runtime DLL under "
        "${FLITZZIP_HIP_PATH}/bin so the release can record the required "
        "AMD driver runtime major version.")
  endif()
  list(GET FLITZZIP_HIP_RUNTIME_DLL_CANDIDATES 0 FLITZZIP_HIP_RUNTIME_DLL)
  get_filename_component(FLITZZIP_HIP_RUNTIME_DLL_NAME
                         "${FLITZZIP_HIP_RUNTIME_DLL}" NAME)
  file(SHA256 "${FLITZZIP_HIP_RUNTIME_DLL}" FLITZZIP_HIP_RUNTIME_DLL_SHA256)
  file(SIZE "${FLITZZIP_HIP_RUNTIME_DLL}" FLITZZIP_HIP_RUNTIME_DLL_SIZE)

  set(FLITZZIP_HIP_CODEC_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_codec.obj")
  set(FLITZZIP_HIP_STATIC_PREFIX_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_static_prefix.obj")
  set(FLITZZIP_HIP_ADAPTIVE_PREFIX_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_adaptive_prefix.obj")
  set(FLITZZIP_HIP_DICTIONARY_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_dictionary_matcher.obj")
  set(FLITZZIP_HIP_SPARSE_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_sparse_pattern.obj")
  set(FLITZZIP_HIP_RANS_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_rans.obj")
  set(FLITZZIP_HIP_RANS_COUNTS_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_rans_counts.obj")
  set(FLITZZIP_HIP_RANS_MODELS_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_rans_models.obj")
  set(FLITZZIP_HIP_RANS_ENCODE_OBJECT
      "${CMAKE_CURRENT_BINARY_DIR}/flitzzip_hip_rans_encode.obj")
  if(FLITZZIP_HIP_COVERAGE_MANIFEST)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(_coverage_admit_args
        -B
        -m
        tools.hip_coverage_product
        admit
        --manifest
        "${FLITZZIP_HIP_COVERAGE_MANIFEST}"
        --sdk
        "${FLITZZIP_HIP_PATH}"
        --arch
        "${FLITZZIP_HIP_ARCH}")
    execute_process(
      COMMAND "${Python3_EXECUTABLE}" ${_coverage_admit_args}
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      RESULT_VARIABLE _coverage_admission
      OUTPUT_VARIABLE _coverage_metadata
      TIMEOUT 60)
    if(NOT _coverage_admission EQUAL 0)
      message(FATAL_ERROR "Development HIP coverage object admission failed")
    endif()
    string(JSON _coverage_host_runtime GET "${_coverage_metadata}" host_runtime)
    add_custom_target(
      flitzzip_hip_coverage_admission
      COMMAND "${Python3_EXECUTABLE}" ${_coverage_admit_args}
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      COMMENT "Admitting exact development HIP coverage objects"
      VERBATIM)
  endif()
  include(cmake/HipKernelObjects.cmake)

  flitzzip_compile_hip_object(
    src/gpu/hip_codec.hip.cpp FLITZZIP_HIP_CODEC_OBJECT
    "Compiling AMD HIP codec object")
  flitzzip_compile_hip_object(
    src/gpu/hip_codec_static_prefix.hip.cpp FLITZZIP_HIP_STATIC_PREFIX_OBJECT
    "Compiling AMD HIP static-prefix codec object")
  flitzzip_compile_hip_object(
    src/gpu/hip_codec_adaptive_prefix.hip.cpp
    FLITZZIP_HIP_ADAPTIVE_PREFIX_OBJECT
    "Compiling AMD HIP adaptive-prefix codec object")
  flitzzip_compile_hip_object(
    src/gpu/hip_dictionary_matcher.hip.cpp FLITZZIP_HIP_DICTIONARY_OBJECT
    "Compiling AMD HIP dictionary codec object")
  flitzzip_compile_hip_object(
    src/gpu/hip_sparse_pattern.hip.cpp FLITZZIP_HIP_SPARSE_OBJECT
    "Compiling AMD HIP sparse-pattern codec object")
  flitzzip_compile_hip_object(
    src/gpu/hip_rans.hip.cpp FLITZZIP_HIP_RANS_OBJECT
    "Compiling AMD HIP compact entropy decoder object")
  flitzzip_compile_hip_object(
    src/gpu/hip_rans_counts.hip.cpp FLITZZIP_HIP_RANS_COUNTS_OBJECT
    "Compiling AMD HIP compact entropy statistics object")
  flitzzip_compile_hip_object(
    src/gpu/hip_rans_models.hip.cpp FLITZZIP_HIP_RANS_MODELS_OBJECT
    "Compiling AMD HIP compact entropy model object")
  flitzzip_compile_hip_object(
    src/gpu/hip_rans_encode.hip.cpp FLITZZIP_HIP_RANS_ENCODE_OBJECT
    "Compiling AMD HIP compact entropy encoder object")
  set(FLITZZIP_HIP_OBJECTS
      "${FLITZZIP_HIP_CODEC_OBJECT}"
      "${FLITZZIP_HIP_STATIC_PREFIX_OBJECT}"
      "${FLITZZIP_HIP_ADAPTIVE_PREFIX_OBJECT}"
      "${FLITZZIP_HIP_DICTIONARY_OBJECT}"
      "${FLITZZIP_HIP_SPARSE_OBJECT}"
      "${FLITZZIP_HIP_RANS_OBJECT}"
      "${FLITZZIP_HIP_RANS_COUNTS_OBJECT}"
      "${FLITZZIP_HIP_RANS_MODELS_OBJECT}"
      "${FLITZZIP_HIP_RANS_ENCODE_OBJECT}")
  add_custom_target(
    flitzzip_hip_object
    DEPENDS ${FLITZZIP_HIP_OBJECTS}
    COMMENT "Preparing AMD HIP codec object")
  # Kernel registration must occur after trusted runtime admission, never in an
  # executable's static constructors. Only a POD dispatch table crosses this
  # DLL.
  add_library(flitzzip_gpu_hip SHARED ${FLITZZIP_HIP_OBJECTS}
                                      src/gpu/hip_kernel_module.cpp)
  add_dependencies(flitzzip_gpu_hip flitzzip_hip_object)
  set_source_files_properties(${FLITZZIP_HIP_OBJECTS}
                              PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
  set_target_properties(
    flitzzip_gpu_hip
    PROPERTIES LINKER_LANGUAGE CXX
               OUTPUT_NAME flitzzip_hip_kernels
               MSVC_RUNTIME_LIBRARY MultiThreaded)
  target_include_directories(flitzzip_gpu_hip
                             PUBLIC src "${FLITZZIP_HIP_PATH}/include")
  target_compile_definitions(
    flitzzip_gpu_hip PRIVATE FLITZZIP_ENABLE_HIP=1 __HIP_PLATFORM_AMD__=1
                             NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(flitzzip_gpu_hip PRIVATE "${FLITZZIP_HIP_LIB}")
  if(FLITZZIP_HIP_COVERAGE_MANIFEST)
    add_dependencies(flitzzip_gpu_hip flitzzip_hip_coverage_admission)
    target_sources(
      flitzzip_gpu_hip
      PRIVATE tools/hip_profile_registration/hip_profile_lifecycle.cpp)
    target_compile_definitions(flitzzip_core
                               PRIVATE FLITZZIP_HIP_DEVICE_COVERAGE=1)
    set_property(TARGET flitzzip_gpu_hip PROPERTY MSVC_RUNTIME_LIBRARY
                                                  MultiThreadedDLL)
    target_link_libraries(flitzzip_gpu_hip PRIVATE "${_coverage_host_runtime}")
  endif()
  target_include_directories(flitzzip_core
                             PUBLIC "${FLITZZIP_HIP_PATH}/include")
  target_compile_definitions(
    flitzzip_core
    PUBLIC __HIP_PLATFORM_AMD__=1
           FLITZZIP_HIP_RUNTIME_DLL_NAME="${FLITZZIP_HIP_RUNTIME_DLL_NAME}"
           FLITZZIP_HIP_KERNEL_DLL_NAME="flitzzip_hip_kernels.dll")
  if(MSVC)
    target_link_libraries(flitzzip_core PUBLIC delayimp)
    target_link_options(flitzzip_core PUBLIC
                        "/DELAYLOAD:${FLITZZIP_HIP_RUNTIME_DLL_NAME}")
  endif()
  target_link_libraries(flitzzip_core PUBLIC "${FLITZZIP_HIP_LIB}")
  target_sources(
    flitzzip_core
    PRIVATE src/gpu/dictionary_candidate.cpp
            src/gpu/sparse_pattern_candidate.cpp
            src/gpu/hip_codec.cpp
            src/gpu/hip_crc.cpp
            src/gpu/hip_codec_static_prefix.cpp
            src/gpu/hip_codec_adaptive_prefix.cpp
            src/gpu/hip_dictionary_matcher.cpp
            src/gpu/hip_sparse_pattern.cpp
            src/gpu/hip_rans.cpp
            src/gpu/hip_rans_statistics.cpp
            src/gpu/hip_rans_encoder.cpp
            src/gpu/hip_kernel_api.cpp)
  target_compile_definitions(flitzzip_core PUBLIC FLITZZIP_ENABLE_HIP=1)
else()
  target_compile_definitions(flitzzip_core PUBLIC FLITZZIP_ENABLE_HIP=0)
endif()
if(WIN32 AND FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  include(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ConfigureRuntimeDependencies.cmake")
  set(FLITZZIP_RUNTIME_MANIFEST
      "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/flitzzip-runtime-dependencies.json"
  )
  set(FLITZZIP_RUNTIME_BASE_MANIFEST
      "${CMAKE_CURRENT_BINARY_DIR}/runtime-base.json")
  set(FLITZZIP_HIP_GENERATED_DIR
      "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
  flitzzip_configure_runtime_dependencies(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake" "${FLITZZIP_RUNTIME_BASE_MANIFEST}"
    "${FLITZZIP_ENABLE_HIP}")
  set(FLITZZIP_RUNTIME_IDENTITY_ARGS)
  set(FLITZZIP_RUNTIME_IDENTITY_DEPENDS libzstd_shared)
  set(FLITZZIP_RUNTIME_IDENTITY_BYPRODUCTS)
  if(FLITZZIP_ENABLE_HIP)
    set(FLITZZIP_HIP_IDENTITY_HEADER
        "${FLITZZIP_HIP_GENERATED_DIR}/flitzzip_hip_kernel_identity.hpp")
    list(
      APPEND
      FLITZZIP_RUNTIME_IDENTITY_ARGS
      "-DINPUT=$<TARGET_FILE:flitzzip_gpu_hip>"
      "-DHEADER=${FLITZZIP_HIP_IDENTITY_HEADER}"
      "-DPACKAGE_VERSION=${FLITZZIP_PACKAGE_VERSION}")
    list(APPEND FLITZZIP_RUNTIME_IDENTITY_DEPENDS flitzzip_gpu_hip)
    list(APPEND FLITZZIP_RUNTIME_IDENTITY_BYPRODUCTS
         "${FLITZZIP_HIP_IDENTITY_HEADER}")
    target_include_directories(
      flitzzip_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
  endif()
  add_custom_target(
    flitzzip_runtime_identity
    BYPRODUCTS ${FLITZZIP_RUNTIME_IDENTITY_BYPRODUCTS}
    COMMAND
      "${CMAKE_COMMAND}" "-DZSTD_DLL=${FLITZZIP_ZSTD_RUNTIME_DLL}"
      "-DWIM_DLL=${FLITZZIP_WIMLIB_RUNTIME_DLL}"
      "-DBASE_MANIFEST=${FLITZZIP_RUNTIME_BASE_MANIFEST}"
      "-DMANIFEST=${FLITZZIP_RUNTIME_MANIFEST}"
      ${FLITZZIP_RUNTIME_IDENTITY_ARGS} -P
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WritePackagedRuntimeIdentity.cmake"
    DEPENDS
      ${FLITZZIP_RUNTIME_IDENTITY_DEPENDS} "${FLITZZIP_WIMLIB_RUNTIME_DLL}"
      "${FLITZZIP_RUNTIME_BASE_MANIFEST}"
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WritePackagedRuntimeIdentity.cmake"
    COMMENT "Binding exact packaged runtime identities"
    VERBATIM)
  add_dependencies(flitzzip_core flitzzip_runtime_identity)
endif()

if(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE)
  string(CONCAT FLITZZIP_LICENSE_NOTICES_MANIFEST
         "${CMAKE_CURRENT_SOURCE_DIR}/resources/licenses/"
         "store-candidate-license-notices.json")
else()
  set(FLITZZIP_LICENSE_NOTICES_MANIFEST
      "${CMAKE_CURRENT_SOURCE_DIR}/resources/licenses/license-notices.json")
endif()
set_property(
  DIRECTORY
  APPEND
  PROPERTY CMAKE_CONFIGURE_DEPENDS "${FLITZZIP_LICENSE_NOTICES_MANIFEST}")
file(READ "${FLITZZIP_LICENSE_NOTICES_MANIFEST}" FLITZZIP_LICENSE_MANIFEST_JSON)
string(JSON FLITZZIP_LICENSE_COUNT LENGTH "${FLITZZIP_LICENSE_MANIFEST_JSON}"
                                          notices)
if(FLITZZIP_LICENSE_COUNT LESS 1)
  message(FATAL_ERROR "License manifest must have nonempty notices")
endif()
math(EXPR FLITZZIP_LICENSE_LAST "${FLITZZIP_LICENSE_COUNT} - 1")
# The application notice remains the exact historical root text; the current
# repository LICENSE is a mixed source-scope index, not an installer EULA.
set(FLITZZIP_APPLICATION_LICENSE_SOURCE
    "LICENSES/AGPL-3.0-historical-root.txt")
set(FLITZZIP_LICENSE_SOURCES)
foreach(license_index RANGE 0 ${FLITZZIP_LICENSE_LAST} 1)
  string(
    JSON
    license_source
    GET
    "${FLITZZIP_LICENSE_MANIFEST_JSON}"
    notices
    ${license_index}
    source)
  if((NOT license_source STREQUAL "${FLITZZIP_APPLICATION_LICENSE_SOURCE}"
      AND NOT license_source MATCHES "^third_party/[A-Za-z0-9_./-]+$")
     OR license_source MATCHES "(^|/)\\.\\.(/|$)"
     OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${license_source}"
     OR IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${license_source}")
    message(FATAL_ERROR "Invalid or missing license source: ${license_source}")
  endif()
  list(APPEND FLITZZIP_LICENSE_SOURCES "${license_source}")
endforeach()
list(REMOVE_DUPLICATES FLITZZIP_LICENSE_SOURCES)
set(FLITZZIP_LICENSE_SOURCE_FILES ${FLITZZIP_LICENSE_SOURCES})
list(TRANSFORM FLITZZIP_LICENSE_SOURCE_FILES
     PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

add_executable(flitzzip_cli src/cli/main.cpp src/cli/memory_benchmark.cpp
                            src/cli/memory_benchmark_source.cpp)
target_link_libraries(flitzzip_cli PRIVATE flitzzip_core)
flitzzip_copy_zstd_runtime(flitzzip_cli)
flitzzip_copy_wimlib_runtime(flitzzip_cli)
if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  install(TARGETS flitzzip_cli RUNTIME DESTINATION bin)
endif()

if(FLITZZIP_BUILD_CPU_RESEARCH)
  add_executable(
    flitzzip_numeric_research
    tools/research/numeric_probe.cpp
    tools/research/structured_codec_tests.cpp
    tools/research/structured_policy.cpp
    tools/research/numeric_transform_tests.cpp
    tools/research/numeric_decimal_tests.cpp
    tools/research/literal_columns_tests.cpp
    tools/research/palette_codec_tests.cpp
    tools/research/marker_codec_tests.cpp
    tools/research/scratch_archive.cpp)
  add_executable(
    flitzzip_native_portfolio_research tools/research/native_portfolio_probe.cpp
                                       tools/research/structured_policy.cpp)
  add_executable(flitzzip_history_candidate_research
                 tools/research/history_candidate_probe.cpp)
  foreach(research_target
          flitzzip_numeric_research flitzzip_native_portfolio_research
          flitzzip_history_candidate_research)
    target_include_directories(${research_target} PRIVATE src/core/structured)
    target_link_libraries(${research_target} PRIVATE flitzzip_core)
    flitzzip_copy_zstd_runtime(${research_target})
  endforeach()
  if(WIN32)
    target_link_libraries(flitzzip_native_portfolio_research PRIVATE psapi)
  endif()
  foreach(research_target
          flitzzip_numeric_research flitzzip_native_portfolio_research
          flitzzip_history_candidate_research)
    if(MSVC)
      target_compile_options(${research_target} PRIVATE /W4 /permissive- /EHsc)
    else()
      target_compile_options(${research_target} PRIVATE -Wall -Wextra
                                                        -Wpedantic)
    endif()
  endforeach()
endif()

# Explicit non-installed measurement targets, never part of ordinary/default
# builds or CTest. The native harness reuses the already admitted core.
if(FLITZZIP_BUILD_CPU_RESEARCH AND WIN32 AND MSVC)
  add_executable(
    flitzzip_packed_cold_measurement EXCLUDE_FROM_ALL
    tools/research/packed_cold_native_measurement.cpp
    tools/research/packed_cold_measurement_model.hpp)
  target_link_libraries(flitzzip_packed_cold_measurement PRIVATE flitzzip_core)
  flitzzip_copy_zstd_runtime(flitzzip_packed_cold_measurement)
  target_compile_options(flitzzip_packed_cold_measurement
                         PRIVATE /W4 /WX /permissive- /EHsc)
  add_executable(
    flitzzip_packed_cold_measurement_model_tests EXCLUDE_FROM_ALL
    tools/research/packed_cold_measurement_model_tests.cpp
    tools/research/packed_cold_measurement_model.hpp)
  target_compile_options(flitzzip_packed_cold_measurement_model_tests
                         PRIVATE /W4 /WX /permissive- /EHsc)
endif()

if(FLITZZIP_BUILD_GUI AND WIN32)
  set(FLITZZIP_BRAND_LOGO_SVG
      "${CMAKE_CURRENT_SOURCE_DIR}/resources/brand/flitzzip-logo.svg")
  set(FLITZZIP_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
  set(FLITZZIP_BRAND_LOGO_HEADER
      "${FLITZZIP_GENERATED_DIR}/flitzzip_brand_logo.hpp")
  set(FLITZZIP_LICENSE_NOTICES_HEADER
      "${FLITZZIP_GENERATED_DIR}/flitzzip_license_notices.hpp")
  add_custom_command(
    OUTPUT "${FLITZZIP_BRAND_LOGO_HEADER}"
    COMMAND
      powershell -NoProfile -ExecutionPolicy Bypass -File
      "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_brand_logo_header.ps1"
      -SvgPath "${FLITZZIP_BRAND_LOGO_SVG}" -OutputPath
      "${FLITZZIP_BRAND_LOGO_HEADER}"
    DEPENDS "${FLITZZIP_BRAND_LOGO_SVG}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_brand_logo_header.ps1"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/flitzzip_brand_logo.psm1"
    COMMENT "Generating canonical FlitzZip logo header"
    VERBATIM)
  add_custom_target(
    flitzzip_brand_logo_header
    DEPENDS "${FLITZZIP_BRAND_LOGO_HEADER}"
    COMMENT "Preparing canonical FlitzZip logo header")
  add_custom_command(
    OUTPUT "${FLITZZIP_LICENSE_NOTICES_HEADER}"
    COMMAND
      powershell -NoProfile -ExecutionPolicy Bypass -File
      "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_license_notices_header.ps1"
      -ManifestPath "${FLITZZIP_LICENSE_NOTICES_MANIFEST}" -RepoRoot
      "${CMAKE_CURRENT_SOURCE_DIR}" -OutputPath
      "${FLITZZIP_LICENSE_NOTICES_HEADER}"
    DEPENDS
      "${FLITZZIP_LICENSE_NOTICES_MANIFEST}" ${FLITZZIP_LICENSE_SOURCE_FILES}
      "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_license_notices_header.ps1"
    COMMENT "Generating FlitzZip license notices header"
    VERBATIM)
  add_custom_target(
    flitzzip_license_notices_header
    DEPENDS "${FLITZZIP_LICENSE_NOTICES_HEADER}"
    COMMENT "Preparing FlitzZip license notices header")
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/src/app/FlitzZip.manifest.in"
                 "${CMAKE_CURRENT_BINARY_DIR}/FlitzZip.manifest" @ONLY)

  # Share the exact GUI implementation with controller tests instead of
  # recompiling app support sources with different flags. Resources remain in
  # each executable.
  add_library(
    flitzzip_gui STATIC
    src/app/main_window.cpp
    src/app/main_window_archive_support.cpp
    src/app/settings_file.cpp
    src/app/settings_json.cpp
    src/app/main_window_commands.cpp
    src/app/main_window_controls.cpp
    src/app/main_window_dragdrop.cpp
    src/app/queue_drop_target.cpp
    src/app/main_window_dropdowns.cpp
    src/app/main_window_extract_jobs.cpp
    src/app/main_window_accessibility.cpp
    src/app/main_window_extract_preview.cpp
    src/app/restore_accessibility.cpp
    src/app/restore_automation.cpp
    src/app/extract_preview.cpp
    src/app/main_window_focus.cpp
    src/app/main_window_folder_size.cpp
    src/app/folder_size.cpp
    src/app/main_window_queue_metadata.cpp
    src/app/queue_metadata.cpp
    src/app/main_window_input.cpp
    src/app/main_window_layout.cpp
    src/app/form_layout.cpp
    src/app/main_window_license_dialog.cpp
    src/app/main_window_monitor.cpp
    src/app/main_window_page_clicks.cpp
    src/app/main_window_pages.cpp
    src/app/main_window_queue_interaction.cpp
    src/app/main_window_render_support.cpp
    src/app/main_window_settings_timers.cpp
    src/app/main_window_shell_render.cpp
    src/app/main_window_startup_support.cpp
    src/app/text_format.cpp)
  add_executable(FlitzZip WIN32 src/app/main.cpp src/app/FlitzZip.rc)
  add_dependencies(flitzzip_gui flitzzip_brand_logo_header
                   flitzzip_license_notices_header)
  target_include_directories(flitzzip_gui PRIVATE "${FLITZZIP_GENERATED_DIR}")
  target_link_libraries(
    flitzzip_gui
    PUBLIC flitzzip_core
           comdlg32
           shell32
           shlwapi
           uxtheme
           dwmapi
           ole32
           oleaut32
           oleacc
           uiautomationcore
           RuntimeObject
           gdiplus
           pdh
           psapi)
  target_compile_definitions(
    flitzzip_gui PUBLIC UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
  target_link_libraries(FlitzZip PRIVATE flitzzip_gui)
  flitzzip_copy_zstd_runtime(FlitzZip)
  flitzzip_copy_wimlib_runtime(FlitzZip)
  if(MSVC)
    target_link_options(
      FlitzZip PRIVATE "/MANIFEST:EMBED"
      "/MANIFESTINPUT:${CMAKE_CURRENT_BINARY_DIR}/FlitzZip.manifest")
  endif()
  if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
    install(TARGETS FlitzZip RUNTIME DESTINATION bin)
  endif()
endif()

if(WIN32)
  target_link_libraries(
    flitzzip_core
    PUBLIC advapi32
           bcrypt
           ntdll
           cabinet
           ole32
           shell32
           wintrust
           version)
  if(MSVC)
    # One inherited platform contract keeps CLI, GUI, and tests out of Windows
    # version-compatibility shims.
    set(FLITZZIP_WINDOWS_MANIFEST
        "${CMAKE_CURRENT_SOURCE_DIR}/src/core/windows-compatibility.manifest")
    target_link_options(flitzzip_core INTERFACE "/MANIFEST:EMBED"
                        "/MANIFESTINPUT:${FLITZZIP_WINDOWS_MANIFEST}")
    set_property(
      TARGET flitzzip_core
      APPEND
      PROPERTY INTERFACE_LINK_DEPENDS "${FLITZZIP_WINDOWS_MANIFEST}")
  endif()
endif()

if(FLITZZIP_BUILD_TESTS)
  enable_testing()
  # Provider-neutral state control is test-only and never installed.
  add_subdirectory(tests/commerce)
  if(TARGET flitzzip_numeric_research)
    add_test(NAME flitzzip_numeric_research_contracts
             COMMAND flitzzip_numeric_research --self-test)
    set_tests_properties(flitzzip_numeric_research_contracts
                         PROPERTIES LABELS correctness)
  endif()
  if(WIN32)
    # This optional target exercises the same production timing owner without
    # linking HIP or app dependencies.
    add_executable(
      flitzzip_neutron_stage_clock_contracts EXCLUDE_FROM_ALL
      tests/cpp/test_main.cpp tests/cpp/test_neutron_stage_clock.cpp)
    target_include_directories(flitzzip_neutron_stage_clock_contracts
                               PRIVATE src tests/cpp)
    target_compile_features(flitzzip_neutron_stage_clock_contracts
                            PRIVATE cxx_std_20)
    target_compile_definitions(flitzzip_neutron_stage_clock_contracts
                               PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    if(MSVC)
      target_compile_options(flitzzip_neutron_stage_clock_contracts PRIVATE /W4
                                                                            /WX)
    endif()
  endif()
  # Compile tests alongside the app targets; only their final executable needs
  # the CLI/GUI prerequisites used by process-level regression cases.
  add_library(
    flitzzip_test_objects OBJECT
    tests/cpp/test_main.cpp
    tests/cpp/test_archive_roundtrip.cpp
    tests/cpp/test_structured_codec.cpp
    tests/cpp/test_lag16.cpp
    tests/cpp/test_packed_archive.cpp
    tests/cpp/test_compact_index.cpp
    tests/cpp/test_zstd_prefix.cpp
    tests/cpp/test_history_archive.cpp
    tests/cpp/test_lzma2_codec.cpp
    tests/cpp/test_ppmd_codec.cpp
    tools/research/structured_codec_tests.cpp
    tools/research/structured_policy.cpp
    tools/research/numeric_transform_tests.cpp
    tools/research/numeric_decimal_tests.cpp
    tools/research/literal_columns_tests.cpp
    tools/research/palette_codec_tests.cpp
    tools/research/marker_codec_tests.cpp
    tools/research/scratch_archive.cpp
    tests/cpp/test_compound_block.cpp
    tests/cpp/test_byte_plane_block.cpp
    tests/cpp/test_archive_verification.cpp
    tests/cpp/test_archive_metadata_failures.cpp
    tests/cpp/test_archive_block_version.cpp
    tests/cpp/test_archive_payload_preflight.cpp
    tests/cpp/test_integrity.cpp
    tests/cpp/test_sha256_provider.cpp
    tests/cpp/test_trusted_runtime.cpp
    tests/cpp/test_archive_format.cpp
    tests/cpp/test_adapter_error_contracts.cpp
    tests/cpp/test_ar_compat.cpp
    tests/cpp/test_archive_name_encoding.cpp
    tests/cpp/test_arc_compat.cpp
    tests/cpp/test_arj_compat.cpp
    tests/cpp/test_base64_compat.cpp
    tests/cpp/test_transfer_failures.cpp
    tests/cpp/test_bzip2_compat.cpp
    tests/cpp/test_compression_streams.cpp
    tests/cpp/test_entropy_sampling.cpp
    tests/cpp/test_huffman_decode.cpp
    tests/cpp/test_rans_block.cpp
    tests/cpp/test_byte_region.cpp
    tests/cpp/test_gpu_rans_decode.cpp
    tests/cpp/test_gpu_rans_operation.cpp
    tests/cpp/test_gpu_rans_counts.cpp
    tests/cpp/test_gpu_rans_models.cpp
    tests/cpp/test_gpu_rans_streams.cpp
    tests/cpp/test_gpu_rans_encoder.cpp
    tests/cpp/test_gzip_headers.cpp
    tests/cpp/test_stream_corruption.cpp
    tests/cpp/test_gpu_telemetry.cpp
    tests/cpp/test_gpu_kernel_boundaries.cpp
    tests/cpp/test_gpu_huffman_decode.cpp
    tests/cpp/test_gpu_neutron_writer.cpp
    tests/cpp/test_gpu_kernel_rejection.cpp
    tests/cpp/test_host_memory_budget.cpp
    tests/cpp/test_memory_benchmark_source.cpp
    tests/cpp/test_cli_statistics.cpp
    src/cli/memory_benchmark.cpp
    src/cli/memory_benchmark_source.cpp
    tests/cpp/test_cpu_scheduling.cpp
    tests/cpp/test_worker_budget.cpp
    tests/cpp/test_windows_compatibility.cpp
    tests/cpp/test_gpu_block_batch.cpp
    tests/cpp/test_cab_compat.cpp
    tests/cpp/test_compat_compression_levels.cpp
    tests/cpp/test_cpio_compat.cpp
    tests/cpp/test_drop_payload.cpp
    tests/cpp/test_queue_drop_target.cpp
    tests/cpp/test_file_manifest.cpp
    tests/cpp/test_gzip_compat.cpp
    tests/cpp/test_hqx_compat.cpp
    tests/cpp/test_iso_compat.cpp
    tests/cpp/test_lha_compat.cpp
    tests/cpp/test_lha_progress.cpp
    tests/cpp/test_lha_pm2.cpp
    tests/cpp/test_lzip_compat.cpp
    tests/cpp/test_lzma_compat.cpp
    tests/cpp/test_macbinary_compat.cpp
    tests/cpp/test_log_retention.cpp
    tests/cpp/test_main_window_archive_support.cpp
    tests/cpp/test_settings_migration.cpp
    tests/cpp/test_settings_json.cpp
    tests/cpp/test_folder_size_cache.cpp
    tests/cpp/test_background_job.cpp
    tests/cpp/test_repaint_request.cpp
    tests/cpp/test_folder_size.cpp
    tests/cpp/test_queue_metadata.cpp
    tests/cpp/test_gdi_back_buffer.cpp
    tests/cpp/test_system_layout.cpp
    tests/cpp/test_form_layout.cpp
    tests/cpp/test_keyboard_focus.cpp
    tests/cpp/test_window_layout.cpp
    tests/cpp/test_operation_summary.cpp
    tests/cpp/test_operation_destination.cpp
    tests/cpp/test_path_safety.cpp
    tests/cpp/test_path_diagnostics.cpp
    tests/cpp/test_publication_state.cpp
    tests/cpp/test_rpm_compat.cpp
    tests/cpp/test_resource_usage.cpp
    tests/cpp/test_sdk_byte_access.cpp
    tests/cpp/test_sevenzip_compat.cpp
    tests/cpp/test_sevenzip_ppmd.cpp
    tests/cpp/test_ppmd_range_guard.cpp
    tests/cpp/test_flzip_gpu_prefix.cpp
    tests/cpp/test_dictionary_matcher.cpp
    tests/cpp/test_neutron_dictionary.cpp
    tests/cpp/test_neutron_stage_clock.cpp
    tests/cpp/test_dictionary_block.cpp
    tests/cpp/test_sparse_pattern_block.cpp
    tests/cpp/test_tar_bzip2_compat.cpp
    tests/cpp/test_tar_gzip_compat.cpp
    tests/cpp/test_tar_compat.cpp
    tests/cpp/test_tar_xz_compat.cpp
    tests/cpp/test_tar_zstd_compat.cpp
    tests/cpp/test_unix_compress_compat.cpp
    tests/cpp/test_uue_compat.cpp
    tests/cpp/test_wim_classic_candidate.cpp
    tests/cpp/test_wim_multi_security_reference_candidate.cpp
    tests/cpp/test_wim_inventory_admission.cpp
    tests/cpp/test_xar_compat.cpp
    tests/cpp/test_xxe_compat.cpp
    tests/cpp/test_xz_compat.cpp
    tests/cpp/test_zstd_compat.cpp
    tests/cpp/test_zip_compat.cpp
    tests/cpp/test_zip_verification.cpp)
  if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
    target_sources(flitzzip_test_objects PRIVATE tests/cpp/test_wim_compat.cpp)
  elseif(FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE)
    add_executable(flitzzip_wim_store_classic_candidate_tests
                   tests/cpp/test_wim_original_only.cpp)
    target_link_libraries(flitzzip_wim_store_classic_candidate_tests
                          PRIVATE flitzzip_core)
    target_compile_definitions(flitzzip_wim_store_classic_candidate_tests
                               PRIVATE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_compile_options(flitzzip_wim_store_classic_candidate_tests
                           PRIVATE /W4 /WX /permissive- /EHsc)
    flitzzip_copy_zstd_runtime(flitzzip_wim_store_classic_candidate_tests)
    add_test(NAME flitzzip_wim_store_classic_candidate_tests
             COMMAND flitzzip_wim_store_classic_candidate_tests)
    set_tests_properties(
      flitzzip_wim_store_classic_candidate_tests
      PROPERTIES TIMEOUT 60
                 LABELS "correctness;original-store-classic-candidate")
  elseif(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE)
    add_executable(flitzzip_wim_store_candidate_tests
                   tests/cpp/test_wim_store_candidate_unavailable.cpp)
    target_link_libraries(flitzzip_wim_store_candidate_tests
                          PRIVATE flitzzip_core)
    target_compile_definitions(flitzzip_wim_store_candidate_tests PRIVATE
                               _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_compile_options(flitzzip_wim_store_candidate_tests PRIVATE /W4 /WX
                           /permissive- /EHsc)
    flitzzip_copy_zstd_runtime(flitzzip_wim_store_candidate_tests)
    add_test(NAME flitzzip_wim_store_candidate_tests
             COMMAND flitzzip_wim_store_candidate_tests)
    set_tests_properties(flitzzip_wim_store_candidate_tests
                         PROPERTIES TIMEOUT 60
                                    LABELS
                                    "correctness;original-store-candidate")
  else()
    add_executable(flitzzip_wim_original_only_tests
                   tests/cpp/test_wim_original_only.cpp)
    target_link_libraries(flitzzip_wim_original_only_tests
                          PRIVATE flitzzip_core)
    target_compile_definitions(flitzzip_wim_original_only_tests PRIVATE
                               _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_compile_options(flitzzip_wim_original_only_tests PRIVATE /W4 /WX
                           /permissive- /EHsc)
    flitzzip_copy_zstd_runtime(flitzzip_wim_original_only_tests)
    add_test(NAME flitzzip_wim_original_only_tests
             COMMAND flitzzip_wim_original_only_tests)
    set_tests_properties(flitzzip_wim_original_only_tests
                         PROPERTIES TIMEOUT 60 LABELS original-wim-engineering)
  endif()
  if(WIN32)
    target_sources(flitzzip_test_objects
                   PRIVATE tests/cpp/test_compression_stream_io.cpp)
  endif()
  if(TARGET flitzzip_gui)
    target_sources(
      flitzzip_test_objects
      PRIVATE tests/cpp/test_main_window_lifecycle.cpp
              tests/cpp/test_main_window_settings.cpp
              tests/cpp/test_main_window_extraction.cpp
              tests/cpp/test_main_window_automation.cpp
              tests/cpp/test_extract_preview.cpp
              tests/cpp/test_main_window_licenses.cpp
              tests/cpp/test_main_window_queue_controls.cpp
              tests/cpp/test_main_window_history_controls.cpp
              tests/cpp/test_main_window_history_scrollbars.cpp
              tests/cpp/test_main_window_job_presentation.cpp
              tests/cpp/test_main_window_logging_preferences.cpp
              tests/cpp/test_settings_dropdown_draft.cpp
              tests/cpp/test_main_window_compression_controls.cpp
              tests/cpp/test_native_window_readiness.cpp)
    target_link_libraries(flitzzip_test_objects PRIVATE flitzzip_gui)
  else()
    target_sources(
      flitzzip_test_objects
      PRIVATE src/app/queue_drop_target.cpp
              src/app/main_window_archive_support.cpp
              src/app/settings_file.cpp
              src/app/main_window_startup_support.cpp
              src/app/settings_json.cpp
              src/app/text_format.cpp
              src/app/folder_size.cpp
              src/app/queue_metadata.cpp
              src/app/form_layout.cpp)
  endif()
  target_link_libraries(flitzzip_test_objects PRIVATE flitzzip_core)
  target_compile_definitions(
    flitzzip_test_objects
    PRIVATE
      FLITZZIP_TEST_GUI_BUILT=$<TARGET_EXISTS:FlitzZip>
      FLITZZIP_TEST_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  add_executable(flitzzip_tests $<TARGET_OBJECTS:flitzzip_test_objects>)
  target_link_libraries(flitzzip_tests PRIVATE flitzzip_core gdi32 user32
                                               shell32 oleaut32 RuntimeObject)
  flitzzip_copy_zstd_runtime(flitzzip_tests)
  flitzzip_copy_wimlib_runtime(flitzzip_tests)
  add_dependencies(flitzzip_tests flitzzip_cli)
  if(TARGET FlitzZip)
    target_sources(flitzzip_tests PRIVATE src/app/FlitzZip.rc)
    target_link_libraries(flitzzip_tests PRIVATE flitzzip_gui)
    add_dependencies(flitzzip_tests FlitzZip)
  endif()
  add_test(NAME flitzzip_tests COMMAND flitzzip_tests)
  set_tests_properties(flitzzip_tests PROPERTIES LABELS mixed-native)
  if(WIN32)
    # Independent stock Cabinet XPRESS-HUFF resource interoperability. No
    # flitzzip_core, wimlib copy, vendor libraries, or install target is linked.
    add_executable(flitzzip_wim_cabinet_stock_tests
                   tests/cpp/wim_cabinet_stock_tests.cpp)
    target_include_directories(flitzzip_wim_cabinet_stock_tests
                               PRIVATE src tools/research/classic_wim_reference)
    target_compile_features(flitzzip_wim_cabinet_stock_tests PRIVATE cxx_std_20)
    target_compile_definitions(flitzzip_wim_cabinet_stock_tests
                               PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN
                                       _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    if(MSVC)
      target_compile_options(flitzzip_wim_cabinet_stock_tests
                             PRIVATE /W4 /WX /permissive- /EHsc)
    else()
      target_compile_options(flitzzip_wim_cabinet_stock_tests
                             PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    target_link_libraries(flitzzip_wim_cabinet_stock_tests
                          PRIVATE cabinet bcrypt)
    add_test(NAME flitzzip_wim_cabinet_stock_tests
             COMMAND flitzzip_wim_cabinet_stock_tests)
    set_tests_properties(flitzzip_wim_cabinet_stock_tests
                         PROPERTIES TIMEOUT 30 LABELS correctness)
  endif()
  add_test(
    NAME flitzzip_hip_object_output_contracts
    COMMAND
      "${CMAKE_COMMAND}" "-DREPO_ROOT=${CMAKE_CURRENT_SOURCE_DIR}"
      "-DOUTPUT_ROOT=${CMAKE_CURRENT_BINARY_DIR}/tests/hip-object-output" -P
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/test_hip_object_output.cmake")
  set_tests_properties(flitzzip_hip_object_output_contracts
                       PROPERTIES TIMEOUT 250 LABELS correctness)
  add_test(
    NAME flitzzip_runtime_manifest_contracts
    COMMAND
      "${CMAKE_COMMAND}" "-DREPO_ROOT=${CMAKE_CURRENT_SOURCE_DIR}"
      "-DOUTPUT_ROOT=${CMAKE_CURRENT_BINARY_DIR}/tests/runtime-manifest" -P
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/test_runtime_manifest.cmake")
  set_tests_properties(flitzzip_runtime_manifest_contracts
                       PROPERTIES TIMEOUT 15 LABELS correctness)
  set(_inventory_contract_dir "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake")
  add_test(
    NAME flitzzip_native_executable_inventory_contracts
    COMMAND
      "${CMAKE_COMMAND}" "-DREPO_ROOT=${CMAKE_CURRENT_SOURCE_DIR}"
      "-DOUTPUT_ROOT=${CMAKE_CURRENT_BINARY_DIR}/tests/native-inventory"
      "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
      "-DTEST_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
      "-DTEST_TOOLSET=${CMAKE_GENERATOR_TOOLSET}" -P
      "${_inventory_contract_dir}/test_native_executable_inventory.cmake")
  set_tests_properties(flitzzip_native_executable_inventory_contracts
                       PROPERTIES TIMEOUT 250 LABELS correctness)
  if(WIN32)
    set(FLITZZIP_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
    include(cmake/ZstdTests.cmake)
    set_tests_properties(
      flitzzip_zstd_bounds_tests flitzzip_zstd_cover_selection_tests
      flitzzip_zstd_legacy_tests flitzzip_zstd_legacy_patch
      flitzzip_zstd_header_contracts PROPERTIES LABELS correctness)
  endif()
endif()

if(FLITZZIP_BUILD_FUZZERS)
  add_executable(flitzzip_archive_index_fuzzer fuzz/archive_index_fuzzer.cpp
                                               src/core/archive_index.cpp)
  target_include_directories(flitzzip_archive_index_fuzzer PRIVATE src)
  target_compile_definitions(flitzzip_archive_index_fuzzer
                             PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_rans_block_fuzzer fuzz/rans_block_fuzzer.cpp
                                            src/core/rans_block.cpp)
  target_include_directories(flitzzip_rans_block_fuzzer PRIVATE src)
  target_compile_definitions(flitzzip_rans_block_fuzzer
                             PRIVATE FLITZZIP_ENABLE_HIP=0)
  target_compile_options(flitzzip_rans_block_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_rans_block_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)

  add_executable(flitzzip_path_safety_fuzzer fuzz/path_safety_fuzzer.cpp
                                             src/core/path_safety.cpp)
  target_include_directories(flitzzip_path_safety_fuzzer PRIVATE src)

  add_executable(flitzzip_cpio_fuzzer fuzz/cpio_fuzzer.cpp)
  target_link_libraries(flitzzip_cpio_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_cpio_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_ar_fuzzer fuzz/ar_fuzzer.cpp)
  target_link_libraries(flitzzip_ar_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_ar_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(
    flitzzip_iso_fuzzer
    fuzz/iso_fuzzer.cpp
    src/iso/iso_adapter.cpp
    src/core/file_manifest.cpp
    src/core/file_publish.cpp
    src/core/windows_directory.cpp
    src/core/path_safety.cpp
    src/core/progress.cpp)
  target_include_directories(flitzzip_iso_fuzzer PRIVATE src)
  target_compile_definitions(flitzzip_iso_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)
  if(WIN32)
    target_link_libraries(flitzzip_iso_fuzzer PRIVATE advapi32 bcrypt ntdll)
  endif()

  add_executable(
    flitzzip_cab_header_fuzzer fuzz/cab_header_fuzzer.cpp
                               src/cab/cab_format.cpp src/core/path_safety.cpp)
  target_include_directories(flitzzip_cab_header_fuzzer PRIVATE src)
  target_compile_definitions(flitzzip_cab_header_fuzzer
                             PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_rpm_header_fuzzer fuzz/rpm_header_fuzzer.cpp
                                            src/rpm/rpm_format.cpp)
  target_include_directories(flitzzip_rpm_header_fuzzer PRIVATE src)
  target_compile_definitions(flitzzip_rpm_header_fuzzer
                             PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_sevenzip_fuzzer fuzz/sevenzip_fuzzer.cpp)
  target_link_libraries(flitzzip_sevenzip_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_sevenzip_fuzzer
                             PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_lha_fuzzer fuzz/lha_fuzzer.cpp)
  target_link_libraries(flitzzip_lha_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_lha_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_xar_fuzzer fuzz/xar_fuzzer.cpp)
  target_link_libraries(flitzzip_xar_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_xar_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_lzma_fuzzer fuzz/lzma_fuzzer.cpp)
  target_link_libraries(flitzzip_lzma_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_lzma_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_lzip_fuzzer fuzz/lzip_fuzzer.cpp)
  target_link_libraries(flitzzip_lzip_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_lzip_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_arj_fuzzer fuzz/arj_fuzzer.cpp)
  target_link_libraries(flitzzip_arj_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_arj_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_arc_fuzzer fuzz/arc_fuzzer.cpp)
  target_link_libraries(flitzzip_arc_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_arc_fuzzer PRIVATE FLITZZIP_ENABLE_HIP=0)

  add_executable(flitzzip_macbinary_fuzzer fuzz/macbinary_fuzzer.cpp)
  target_link_libraries(flitzzip_macbinary_fuzzer PRIVATE flitzzip_core)
  target_compile_definitions(flitzzip_macbinary_fuzzer
                             PRIVATE FLITZZIP_ENABLE_HIP=0)

  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(
      FATAL_ERROR
        "FLITZZIP_BUILD_FUZZERS requires a compiler with libFuzzer support.")
  endif()
  target_compile_options(flitzzip_archive_index_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_path_safety_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_cpio_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_ar_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_iso_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_cab_header_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_rpm_header_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_sevenzip_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_lha_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_xar_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_lzma_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_lzip_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_arj_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_arc_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_compile_options(flitzzip_macbinary_fuzzer
                         PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_archive_index_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_path_safety_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_cpio_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_ar_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_iso_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_cab_header_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_rpm_header_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_sevenzip_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_lha_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_xar_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_lzma_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_lzip_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_arj_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_arc_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
  target_link_options(flitzzip_macbinary_fuzzer PRIVATE
                      -fsanitize=fuzzer,address,undefined)
endif()

if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  install(FILES README.md SECURITY.md CONTRIBUTING.md DESTINATION .)
  install(
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/${FLITZZIP_APPLICATION_LICENSE_SOURCE}"
    DESTINATION .
    RENAME LICENSE)
  foreach(license_source IN LISTS FLITZZIP_LICENSE_SOURCES)
    get_filename_component(license_source_dir "${license_source}" DIRECTORY)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/${license_source}"
            DESTINATION "licenses/${license_source_dir}")
  endforeach()
  install(FILES resources/licenses/license-notices.json DESTINATION licenses)
  if(WIN32)
    install(FILES "${FLITZZIP_ZSTD_RUNTIME_DLL}" DESTINATION bin)
    install(FILES "${FLITZZIP_WIMLIB_RUNTIME_DLL}" DESTINATION bin)
  endif()
  install(DIRECTORY docs DESTINATION .)
  install(DIRECTORY resources/brand resources/benchmarks DESTINATION resources)
  if(FLITZZIP_ENABLE_HIP)
    install(TARGETS flitzzip_gpu_hip RUNTIME DESTINATION bin)
  endif()
  if(WIN32)
    install(FILES "${FLITZZIP_RUNTIME_MANIFEST}" DESTINATION .)
  endif()

  set(CPACK_PACKAGE_NAME "FlitzZip")
  set(CPACK_PACKAGE_VENDOR "Efstratios Mitridis")
  set(CPACK_PACKAGE_VERSION "${FLITZZIP_PACKAGE_NUMERIC_VERSION}")
  set(CPACK_PACKAGE_VERSION_MAJOR "${FLITZZIP_PACKAGE_VERSION_MAJOR}")
  set(CPACK_PACKAGE_VERSION_MINOR "${FLITZZIP_PACKAGE_VERSION_MINOR}")
  set(CPACK_PACKAGE_VERSION_PATCH "${FLITZZIP_PACKAGE_VERSION_PATCH}")
  set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
      "Native Windows AMD HIP archive application")
  set(CPACK_PACKAGE_INSTALL_DIRECTORY "FlitzZip")
  set(CPACK_PACKAGE_EXECUTABLES "FlitzZip" "FlitzZip")
  set(CPACK_PACKAGE_FILE_NAME "FlitzZip-${FLITZZIP_PACKAGE_VERSION}-win64")
  set(CPACK_SYSTEM_NAME "win64")
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/${FLITZZIP_APPLICATION_LICENSE_SOURCE}"
    "${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt" COPYONLY)
  set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_BINARY_DIR}/LICENSE.txt")
  set(CPACK_WIX_VERSION 4)
  set(CPACK_WIX_UPGRADE_GUID "${FLITZZIP_WIX_UPGRADE_GUID}")
  set(CPACK_WIX_PRODUCT_GUID "${FLITZZIP_WIX_PRODUCT_GUID}")
  set(CPACK_WIX_INSTALL_SCOPE "${FLITZZIP_MSI_INSTALL_SCOPE}")
  set(CPACK_WIX_UI_REF "WixUI_FeatureTree")
  set(CPACK_WIX_PRODUCT_ICON
      "${CMAKE_CURRENT_SOURCE_DIR}/resources/app/flitzzip.ico")
  set(CPACK_WIX_EXTRA_SOURCES
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/flitzzip_desktop_shortcut.wxs")
  set(CPACK_WIX_PATCH_FILE
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/flitzzip_wix_patch.xml")
  if(FLITZZIP_MSI_INSTALL_SCOPE STREQUAL "perMachine")
    set(CPACK_WIX_ROOT_FOLDER_ID "ProgramFiles<64>Folder")
  endif()
endif()
include(cmake/FlitzZipPrecompiledHeaders.cmake)
flitzzip_enable_precompiled_headers()

if(FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING)
  set(CPACK_GENERATOR "ZIP")
  set(CPACK_FLITZZIP_PACKAGE_VERSION "${FLITZZIP_PACKAGE_VERSION}")
  set(CPACK_PROJECT_CONFIG_FILE
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FlitzZipMsiVersion.cmake")
  include(CPack)
endif()

include(cmake/NativeExecutableInventory.cmake)
flitzzip_write_native_executable_inventory()
