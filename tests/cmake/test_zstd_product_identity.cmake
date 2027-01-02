# Purpose: Invert only the exact current public cursor repair for a passive
# previous-cache fixture. The full before/after hashes independently pin both
# generated headers; this never admits an unknown source or compiles a fixture.
function(recreate_zstd_previous_public_cursor content output)
  string(SHA256 actual "${content}")
  if(NOT actual STREQUAL
     "666e3866b4b01e8bccb6fe389a9b917461c08b67e33cd91a17bb60c510046dae")
    message(FATAL_ERROR "Current public cursor fixture identity mismatch")
  endif()
  string(
    CONCAT current_contract
           " * Outputs: Publishes byte positions only on success in "
           "shipped v0.5-0.7;\n"
           " * an error leaves those public positions unchanged for the "
           "failing call.\n"
           " * Caller storage is not rolled back; discard output from "
           "a failing call. */")
  string(
    CONCAT previous_contract
           " * Outputs: Updates byte positions and returns the native "
           "hint/error without replacing public buffer identities. */")
  string(REPLACE "${current_contract}" "${previous_contract}" content
                 "${content}")
  foreach(version IN ITEMS 5 6 7)
    set(guard
        "                if (ZBUFFv0${version}_isError(hintSize)) return hintSize;\n")
    string(REPLACE "${guard}" "" content "${content}")
  endforeach()
  string(SHA256 actual "${content}")
  if(NOT actual STREQUAL
     "91a68c85c18479023cdb635e1bf704cdb65719e4bb14748e14a8c1a1b5e25260")
    message(FATAL_ERROR "Previous public cursor fixture identity mismatch")
  endif()
  set(${output}
      "${content}"
      PARENT_SCOPE)
endfunction()

# Purpose: Verify rename migration against independently pinned old identities.
# Inputs: A freshly generated dependency tree and a private scratch directory.
# Outputs: Rejects source drift, missing migration, changed output or lost
# idempotence; fixtures are passive source bytes and never compiled.
function(check_zstd_product_identity fresh scratch)
  include("${REPO_ROOT}/cmake/ZstdProductIdentity.cmake")
  # Freeze the complete current output identities separately from the older
  # product-rename identities. Both the cursor and legacy block-cap repairs
  # postdate the rename; recreate the genuine preceding sources before renaming.
  set(current_hashes
      "5a1a7a1ab14e4d930d586bf84ca0d015180df197abe2690767fce6712cb77d35"
      "666e3866b4b01e8bccb6fe389a9b917461c08b67e33cd91a17bb60c510046dae"
      "04071b65c6a7f6de3b0196bf10438b673cc2e7138f2e810a49a40dab3cf93b60"
      "38497950d1579e9da76de0e952ae143d78f9b8f302a6dfbce59bddf9f02d89ed"
      "29ed6cc74e8c6413dcd693bf402a4f732613e1134bfc3905906f306b8100f5a8")
  set(legacy_limits BLOCKSIZE ZSTDv06_BLOCKSIZE_MAX ZSTDv07_BLOCKSIZE_ABSOLUTEMAX)

  # Direct same-product pre-cursor migration: do not rely on the historical
  # rename adapter to reach this predecessor. Only this one header is older.
  set(previous_cursor "${scratch}/previous-public-cursor")
  file(COPY "${fresh}/" DESTINATION "${previous_cursor}")
  set(path "${previous_cursor}/${_zstd_identity_1_path}")
  file(READ "${path}" content)
  recreate_zstd_previous_public_cursor("${content}" content)
  file(WRITE "${path}.fixture" "${content}")
  configure_file("${path}.fixture" "${path}" @ONLY NEWLINE_STYLE LF)
  file(SHA256 "${path}" actual)
  if(NOT actual STREQUAL _zstd_identity_1_new)
    message(FATAL_ERROR "Previous public cursor fixture write identity mismatch")
  endif()
  flitzzip_patch_zstd_legacy("${previous_cursor}")
  list(GET current_hashes 1 current_hash)
  file(SHA256 "${path}" actual)
  if(NOT actual STREQUAL current_hash)
    message(FATAL_ERROR "Previous public cursor migration differs from fresh source")
  endif()

  set(previous "${scratch}/previous-product")
  file(COPY "${fresh}/" DESTINATION "${previous}")
  foreach(index RANGE 0 4 1)
    set(key "_zstd_identity_${index}")
    set(path "${previous}/${${key}_path}")
    list(GET current_hashes ${index} current_hash)
    file(SHA256 "${path}" actual)
    if(NOT actual STREQUAL current_hash)
      message(FATAL_ERROR "Current product migration fixture identity mismatch")
    endif()
    file(READ "${path}" content)
    if(index EQUAL 1)
      recreate_zstd_previous_public_cursor("${content}" content)
    elseif(index GREATER_EQUAL 2)
      math(EXPR limit_index "${index} - 2")
      list(GET legacy_limits ${limit_index} limit)
      set(guard "    if (cSize > ${limit}) return ERROR(corruption_detected);\n")
      string(REPLACE "${guard}" "" content "${content}")
    endif()
    string(SHA256 actual "${content}")
    if(NOT actual STREQUAL "${${key}_new}")
      message(FATAL_ERROR "Preceding product migration fixture identity mismatch")
    endif()
    string(REPLACE "FlitzZip" "SuperZip" content "${content}")
    string(REPLACE "flitzzip" "superzip" content "${content}")
    string(REPLACE "FLITZZIP" "SUPERZIP" content "${content}")
    file(WRITE "${path}.fixture" "${content}")
    configure_file("${path}.fixture" "${path}" @ONLY NEWLINE_STYLE LF)
    file(SHA256 "${path}" actual)
    if(NOT actual STREQUAL "${${key}_old}")
      message(
        FATAL_ERROR
          "Product migration fixture identity mismatch: ${path}; ${actual}")
    endif()
  endforeach()
  # Drift in each distinct migration class must remain a refusal, including
  # the public legacy stream header and a cap-revised decoder.
  foreach(index IN ITEMS 0 1 2)
    set(key "_zstd_identity_${index}")
    set(drift "${scratch}/product-drift-${index}")
    file(COPY "${previous}/" DESTINATION "${drift}")
    set(path "${drift}/${${key}_path}")
    file(APPEND "${path}" "\n/* Unknown preceding cache revision. */\n")
    require_rejection("${drift}" "Zstandard patch source identity mismatch"
                      "${${key}_path}")
  endforeach()
  foreach(pass RANGE 1 2 1)
    flitzzip_patch_zstd_legacy("${previous}")
    foreach(index RANGE 0 4 1)
      set(key "_zstd_identity_${index}")
      list(GET current_hashes ${index} current_hash)
      file(SHA256 "${previous}/${${key}_path}" actual)
      if(NOT actual STREQUAL current_hash)
        message(FATAL_ERROR "Product cache migration differs from fresh source")
      endif()
    endforeach()
  endforeach()
endfunction()
