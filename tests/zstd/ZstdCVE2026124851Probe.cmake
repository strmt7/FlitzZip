include("${CMAKE_CURRENT_LIST_DIR}/ProbeOutput.cmake")

# Compile only the exact generated literal-padding and continuity helpers in a
# private regression. The complete source hash is the product patch identity.
function(flitzzip_generate_zstd_cve_2026_124851_probe source output)
  file(SHA256 "${source}" actual)
  if(NOT actual STREQUAL
     "28efa165c91f86132b205dd93da74dd72b72ae4783d45b4d19ccd967419dfc65")
    message(FATAL_ERROR "Zstandard CVE probe source identity mismatch")
  endif()
  get_filename_component(decompress_directory "${source}" DIRECTORY)
  set(internal_header "${decompress_directory}/zstd_decompress_internal.h")
  file(SHA256 "${internal_header}" header_hash)
  if(NOT header_hash STREQUAL
     "73217b49a644c0fcf567b70677cae31449ba9f50a235ef3b681001c3f36dc56d")
    message(FATAL_ERROR "Zstandard CVE probe private declarations changed")
  endif()
  file(READ "${source}" content)
  string(FIND "${content}" "static void ZSTD_zeroLiteralsBufferPadding(" begin)
  string(FIND "${content}" "typedef struct {\n    size_t lhSize;" end)
  if(begin LESS 0 OR end LESS_EQUAL begin)
    message(FATAL_ERROR "Zstandard CVE literal helper boundary changed")
  endif()
  math(EXPR length "${end} - ${begin}")
  string(SUBSTRING "${content}" ${begin} ${length} padding)
  string(FIND "${content}"
         "ZSTD_ALLOW_POINTER_OVERFLOW_ATTR\nvoid ZSTD_checkContinuity(" begin)
  string(FIND "${content}" "\n\nsize_t ZSTD_decompressBlock_deprecated" end)
  if(begin LESS 0 OR end LESS_EQUAL begin)
    message(FATAL_ERROR "Zstandard CVE continuity helper boundary changed")
  endif()
  math(EXPR length "${end} - ${begin}")
  string(SUBSTRING "${content}" ${begin} ${length} continuity)
  string(REPLACE "void ZSTD_checkContinuity("
                 "static void flitzzip_probe_continuity("
                 probe_continuity "${continuity}")
  set(bridge_file
      "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/zstd_cve_2026_124851_probe.c")
  file(READ "${bridge_file}" bridge)
  flitzzip_register_probe_inputs("${source}" "${internal_header}"
                                "${bridge_file}")
  string(CONCAT probe "#include \"decompress/zstd_decompress_internal.h\"\n"
         "${padding}\n${probe_continuity}\n${bridge}")
  flitzzip_write_probe_if_changed("${output}" "${probe}")
  string(SHA256 padding_hash "${padding}")
  string(SHA256 continuity_hash "${continuity}")
  string(SHA256 bridge_hash "${bridge}")
  string(CONCAT identity "source_sha256=${actual}\n"
         "header_sha256=${header_hash}\n" "padding_sha256=${padding_hash}\n"
         "continuity_sha256=${continuity_hash}\n"
         "bridge_sha256=${bridge_hash}\n")
  flitzzip_write_probe_if_changed("${output}.source-identity" "${identity}")
endfunction()
