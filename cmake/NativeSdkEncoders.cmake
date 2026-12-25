# Compile the pinned single-threaded native encoder members and the one
# explicitly reviewed PPMd interval-validation adaptation. The existing
# production decoder/CPU-arch target remains the only implementation of its
# symbols. No sample tool is built or shipped.
set(FLITZZIP_NATIVE_SDK_ENCODER_MEMBERS
    "C/Lzma2Enc.c"
    "C/LzmaEnc.c"
    "C/LzFind.c"
    "C/LzFindOpt.c"
    "C/Lzma2Enc.h"
    "C/LzmaEnc.h"
    "C/LzFind.h"
    "C/LzHash.h"
    "C/CpuArch.h"
    "C/Precomp.h"
    "C/Compiler.h"
    "C/7zTypes.h"
    "C/7zWindows.h"
    "C/Lzma2Dec.h"
    "C/LzmaDec.h"
    "C/Ppmd7.h"
    "C/Ppmd.h")
set(FLITZZIP_NATIVE_SDK_ENCODER_MEMBER_SHA256
    "dde44e4ec42bda44d595012bbf0d7de9c414f088a7d99b4b167cd36654a2f5f0"
    "ed1dd46205e3e55c39a2d3daaece5786492a11875150dc6df9dbf1101a244a50"
    "546a2732ef38443ff308f52fb48f9d910886de2a5331622657894617f17efd35"
    "1bc3b1d789e310e0f2e8436a112245808e28f05b8c4a8813919215e9c4552ae4"
    "525df865592a974e249810eb23e63ab9ae7a6a4a0f4d583fb97849fb0c983ac5"
    "07735dae37dd441c4a65dd4747fe3b8ec2606978494c90547703feb031bc49fc"
    "8851874557d312f0ead5d499fe19d72fe93f020028f1ff8ad9690d166329b1e4"
    "0b62b556951fe8448963dc8facc0f3c9ae9e0d00141e23133017c18a40a622f4"
    "207f823fe5c7c0e3b13349f27f6e53946844da1dd4bcfa3abc72bd1357b833c5"
    "88acadbc12902012872fa29337c86564bb8f9198d6be416aad6119bb537425d1"
    "cfafaa89ba98a7f4f38cc589533fc03facb98ae1176dfe29d58217767ed5f149"
    "126c3ce886391042443fcc82764d26be7aacda2298588c6ec9bb7ce8c7b47732"
    "228be01470e87c8cee44ee2e6c1cc2a431ed26ec3a325edfbaa166b7ef4f492e"
    "9f91dc1124b0767ceb77dd084259899bd4bcf88182dba906cdd182ab674fe31c"
    "3a3b0ece1ba58601a8265a421a91b9720b39ee92ce898fadecb22f052bc3011f"
    "dbb8572208a5670dd01be9121c3a65870ccc50d82b47dd959f5f811be7f0e459"
    "0356e2eb0258e3723bf49355d97e52a712a9abfdda60f177410a406353e056dd")

# Purpose: Check the exact extracted encoder source and header graph. Inputs:
# Build-owned extraction root and output variable name. Outputs: TRUE only when
# every selected regular source member has its pinned bytes.
function(flitzzip_native_sdk_encoder_members_match root result)
  set(matches TRUE)
  set(index 0)
  foreach(name IN LISTS FLITZZIP_NATIVE_SDK_ENCODER_MEMBERS)
    list(GET FLITZZIP_NATIVE_SDK_ENCODER_MEMBER_SHA256 ${index} expected)
    math(EXPR index "${index} + 1")
    if(NOT EXISTS "${root}/${name}")
      set(matches FALSE)
      break()
    endif()
    file(SHA256 "${root}/${name}" actual)
    if(NOT actual STREQUAL expected)
      set(matches FALSE)
      break()
    endif()
  endforeach()
  set(${result}
      "${matches}"
      PARENT_SCOPE)
endfunction()

# Purpose: Admit and retain the exact bounded PPMd adaptation beside the
# verified original headers. Inputs: caller-owned root. Output: selected member.
function(flitzzip_native_sdk_ppmd_guard_member root result)
  # The pristine encoder remains in the verified publisher archive only.
  # Use a distinct local adaptation next to its unchanged exact upstream
  # headers. Never repair or overwrite an unexpected build-owned member.
  set(ppmd_guard_source_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lzma_sdk")
  set(ppmd_guard_source
      "${ppmd_guard_source_dir}/encoder_adaptations/Ppmd7Enc.c")
  set(ppmd_guard_sha
      "8bc29fe4451d16016fa5844c2531b8eb1ce5ac60e6d83bd38476e3e68db4ec3b")
  set(ppmd_guard_member "${root}/C/Ppmd7Enc-flitz-r1.c")
  if(IS_SYMLINK "${root}" OR IS_SYMLINK "${root}/C" OR
     IS_SYMLINK "${ppmd_guard_source}" OR IS_SYMLINK "${ppmd_guard_member}" OR
     NOT EXISTS "${ppmd_guard_source}" OR IS_DIRECTORY "${ppmd_guard_source}")
    message(FATAL_ERROR "PPMd interval adaptation source ownership differs")
  endif()
  file(SHA256 "${ppmd_guard_source}" ppmd_guard_actual)
  if(NOT ppmd_guard_actual STREQUAL ppmd_guard_sha)
    message(FATAL_ERROR "PPMd interval adaptation source differs")
  endif()
  if(NOT EXISTS "${ppmd_guard_member}")
    configure_file("${ppmd_guard_source}" "${ppmd_guard_member}" COPYONLY)
  endif()
  set_property(
    DIRECTORY
    APPEND
    PROPERTY CMAKE_CONFIGURE_DEPENDS "${ppmd_guard_source}"
             "${ppmd_guard_member}")
  if(IS_SYMLINK "${ppmd_guard_member}" OR IS_DIRECTORY "${ppmd_guard_member}")
    message(FATAL_ERROR "PPMd interval adaptation member ownership differs")
  endif()
  file(SHA256 "${ppmd_guard_member}" ppmd_guard_actual)
  if(NOT ppmd_guard_actual STREQUAL ppmd_guard_sha)
    message(FATAL_ERROR "PPMd interval adaptation member differs")
  endif()
  set(${result} "${ppmd_guard_member}" PARENT_SCOPE)
endfunction()

# Purpose: Build the immutable in-process SDK encoder and the local bounded
# owner. Inputs: Existing pinned provenance directory and decoder target from
# the main build. Outputs: A static encoder target; rejects a missing or altered
# archive/member.
function(flitzzip_add_native_sdk_encoders)
  set(package_dir
      "${CMAKE_CURRENT_SOURCE_DIR}/third_party/upstream/lzma-sdk/26.06")
  set(package "${package_dir}/lzma2606.7z")
  set(expected
      "1d9da340870b12712e9068be178a4436fbad785486b62aed6e2aa88ea1e3bb65")
  file(READ "${package_dir}/SHA256SUMS" manifest)
  string(STRIP "${manifest}" manifest)
  if(NOT manifest STREQUAL "${expected}  lzma2606.7z")
    message(FATAL_ERROR "LZMA SDK encoder provenance manifest differs")
  endif()
  file(SHA256 "${package}" actual)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "LZMA SDK encoder provenance archive differs")
  endif()
  set(root "${CMAKE_CURRENT_BINARY_DIR}/lzma-sdk-26.06-encoder")
  # The unused pristine C/Ppmd7Enc.c remains in the verified 26.06 archive.
  # SHA-256: 621585e5317d0fc208d3e115e2bc6ae581db4101afedbc48adc03c5db41c1d45
  # The local guarded adaptation is the only selected PPMd encoder.
  # Refuse stale generated original source without deleting or overwriting it.
  if(IS_SYMLINK "${root}" OR IS_SYMLINK "${root}/C")
    message(FATAL_ERROR "LZMA SDK encoder extraction root ownership differs")
  endif()
  set(unused_ppmd "${root}/C/Ppmd7Enc.c")
  if(EXISTS "${unused_ppmd}" OR IS_SYMLINK "${unused_ppmd}")
    message(FATAL_ERROR
            "Stale pristine PPMd encoder member; use a fresh owned "
            "build directory")
  endif()
  flitzzip_native_sdk_encoder_members_match("${root}" matches)
  if(NOT matches)
    file(MAKE_DIRECTORY "${root}")
    execute_process(
      COMMAND "${CMAKE_COMMAND}" -E tar xf "${package}"
              ${FLITZZIP_NATIVE_SDK_ENCODER_MEMBERS}
      WORKING_DIRECTORY "${root}"
      RESULT_VARIABLE extract_result)
    if(NOT extract_result EQUAL 0)
      message(FATAL_ERROR "LZMA SDK encoder member extraction failed")
    endif()
    flitzzip_native_sdk_encoder_members_match("${root}" matches)
    if(NOT matches)
      message(FATAL_ERROR "Extracted LZMA SDK encoder source graph differs")
    endif()
  endif()
  if(EXISTS "${unused_ppmd}" OR IS_SYMLINK "${unused_ppmd}")
    message(FATAL_ERROR "Unexpected pristine PPMd encoder member in extraction")
  endif()
  flitzzip_native_sdk_ppmd_guard_member("${root}" ppmd_guard_member)
  add_library(
    flitzzip_native_sdk_encoders STATIC
    "${root}/C/Lzma2Enc.c"
    "${root}/C/LzmaEnc.c"
    "${root}/C/LzFind.c"
    "${root}/C/LzFindOpt.c"
    "${ppmd_guard_member}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/lzma2_codec.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/ppmd_codec.cpp")
  target_include_directories(
    flitzzip_native_sdk_encoders PRIVATE "${root}/C"
                                         "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_features(flitzzip_native_sdk_encoders PRIVATE cxx_std_20)
  target_compile_definitions(flitzzip_native_sdk_encoders
                             PRIVATE Z7_ST _CRT_SECURE_NO_WARNINGS)
  target_link_libraries(flitzzip_native_sdk_encoders PRIVATE lzma_sdk_7z)
  if(MSVC)
    target_compile_options(
      flitzzip_native_sdk_encoders
      PRIVATE /wd4244 /wd4267 /wd4334 $<$<COMPILE_LANGUAGE:CXX>:/W4>
              $<$<COMPILE_LANGUAGE:CXX>:/permissive->
              $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
  else()
    target_compile_options(
      flitzzip_native_sdk_encoders
      PRIVATE -Wno-conversion
              -Wno-sign-conversion
              $<$<COMPILE_LANGUAGE:CXX>:-Wall>
              $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
              $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>)
  endif()
endfunction()
