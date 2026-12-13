#!/bin/bash -eu
set -euo pipefail

: "${CXX:?ClusterFuzzLite did not provide CXX}"
: "${CXXFLAGS:?ClusterFuzzLite did not provide CXXFLAGS}"
: "${LIB_FUZZING_ENGINE:?ClusterFuzzLite did not provide LIB_FUZZING_ENGINE}"
: "${OUT:?ClusterFuzzLite did not provide OUT}"

CC="${CC:-clang}"
CFLAGS="${CFLAGS:-$CXXFLAGS}"

# The pinned base image's undefined-check list omits alignment; byte parsers need it.
if [[ "${SANITIZER:-}" == "undefined" ]]; then
  alignment_flags="-fsanitize=alignment -fno-sanitize-recover=alignment"
  export CFLAGS="$CFLAGS $alignment_flags"
  export CXXFLAGS="$CXXFLAGS $alignment_flags"
fi

# ClusterFuzzLite supplies whitespace-separated flag arguments. Split once into
# arrays without pathname expansion; quotes and shell operators remain data.
IFS=$' \t\n' read -r -d '' -a C_FLAGS < <(printf '%s\0' "$CFLAGS")
IFS=$' \t\n' read -r -d '' -a CXX_FLAGS < <(printf '%s\0' "$CXXFLAGS")

COMMON_FLAGS=(
  -std=c++20
  -Isrc
  -Ithird_party/lzma_sdk/C
  -Ithird_party/lhasa/lib/public
  -Ithird_party/lhasa/lib
  -DFLITZZIP_ENABLE_HIP=0
  -DFLITZZIP_MINIZ_FUZZ_ALLOCATOR=1
  -DFUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION=1
)

CORE_SOURCES=(
  src/core/path_safety.cpp
  src/core/file_manifest.cpp
  src/core/file_publish.cpp
  src/core/progress.cpp
)

MINIZ_SOURCE="third_party/miniz"
MINIZ_SOURCES=(miniz.c miniz_tdef.c miniz_tinfl.c)

LZMA_SDK_SOURCES=(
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
  third_party/lzma_sdk/C/Delta.c
  third_party/lzma_sdk/C/Lzma2Dec.c
  third_party/lzma_sdk/C/LzmaDec.c
  third_party/lzma_sdk/C/Ppmd7.c
  third_party/lzma_sdk/C/Ppmd7Dec.c
)

LHASA_SOURCES=(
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
  third_party/lhasa/lib/pm2_decoder.c
)

build_miniz_objects() {
  local source_dir="$1"
  local object_dir="$2"
  mkdir -p "$object_dir"
  local objects=()
  for source_name in "${MINIZ_SOURCES[@]}"; do
    local source="$source_dir/$source_name"
    local object="$object_dir/$(basename "$source_name" .c).o"
    "$CC" "${C_FLAGS[@]}" -std=c11 -I"$source_dir" \
      -DUSE_EXTERNAL_MZCRC -DFLITZZIP_MINIZ_FUZZ_ALLOCATOR=1 -DFUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION=1 \
      -Wno-conversion -Wno-sign-conversion -c "$source" -o "$object"
    objects+=("$object")
  done
  printf '%s\n' "${objects[@]}"
}

build_lzma_sdk_objects() {
  local object_dir="$1"
  mkdir -p "$object_dir"
  local objects=()
  for source in "${LZMA_SDK_SOURCES[@]}"; do
    local object="$object_dir/$(basename "$source" .c).o"
    local miniz_flags=()
    if [[ "$source" == "third_party/lzma_sdk/C/7zDec.c" ]]; then
      # Match miniz_tinfl.c's configuration before 7zDec.c includes the low-level header.
      miniz_flags=(
        -I"$MINIZ_SOURCE" -DFLITZZIP_MINIZ_FUZZ_ALLOCATOR=1 -DFUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION=1
        -DMINIZ_NO_ZLIB_COMPATIBLE_NAMES -include "$MINIZ_SOURCE/miniz.h"
      )
    fi
    "$CC" "${C_FLAGS[@]}" -std=c11 -Ithird_party/lzma_sdk/C "${miniz_flags[@]}" -DZ7_EXTRACT_ONLY -DZ7_PPMD_SUPPORT \
      -Wno-conversion -Wno-sign-conversion -c "$source" -o "$object"
    objects+=("$object")
  done
  local wire_object="$object_dir/CpuArchByteAccess.o"
  "$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" -Ithird_party/lzma_sdk/C \
    -c third_party/lzma_sdk/C/CpuArchByteAccess.cpp -o "$wire_object"
  objects+=("$wire_object")
  printf '%s\n' "${objects[@]}"
}

build_lhasa_objects() {
  local object_dir="$1"
  mkdir -p "$object_dir"
  local objects=()
  for source in "${LHASA_SOURCES[@]}"; do
    local object="$object_dir/$(basename "$source" .c).o"
    "$CC" "${C_FLAGS[@]}" -std=c11 -Ithird_party/lhasa/lib/public -Ithird_party/lhasa/lib \
      -Wno-conversion -Wno-sign-conversion -c "$source" -o "$object"
    objects+=("$object")
  done
  printf '%s\n' "${objects[@]}"
}

# Purpose: Compile shared C++ sources once per sanitizer run and exact include-context variant.
# Inputs: Object directory, optional include flags, and ClusterFuzzLite's compiler/flags; every object is rebuilt.
# Outputs: Prints the ordered object paths; compiler errors fail the build before any target links.
build_core_objects() {
  local object_dir="$1"
  shift
  mkdir -p "$object_dir"
  local objects=()
  for source in "${CORE_SOURCES[@]}"; do
    local object="$object_dir/$(basename "$source" .cpp).o"
    "$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" "$@" -c "$source" -o "$object"
    objects+=("$object")
  done
  printf '%s\n' "${objects[@]}"
}

build_core_objects "$OUT/core-objects" > "$OUT/core-objects.list"
mapfile -t CORE_OBJECTS < "$OUT/core-objects.list"
PATH_SAFETY_OBJECT="${CORE_OBJECTS[0]}"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/archive_index_fuzzer.cpp \
  src/core/archive_index.cpp \
  -o "$OUT/flitzzip_archive_index_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/rans_block_fuzzer.cpp src/core/rans_block.cpp \
  -o "$OUT/flitzzip_rans_block_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/path_safety_fuzzer.cpp \
  "$PATH_SAFETY_OBJECT" \
  -o "$OUT/flitzzip_path_safety_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/ar_fuzzer.cpp \
  src/ar/ar_adapter.cpp \
  src/core/archive_name_encoding.cpp \
  "${CORE_OBJECTS[@]}" \
  -o "$OUT/flitzzip_ar_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/iso_fuzzer.cpp \
  src/iso/iso_adapter.cpp \
  "${CORE_OBJECTS[@]}" \
  -o "$OUT/flitzzip_iso_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/cab_header_fuzzer.cpp \
  src/cab/cab_format.cpp \
  src/core/archive_name_encoding.cpp \
  "$PATH_SAFETY_OBJECT" \
  -o "$OUT/flitzzip_cab_header_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/rpm_header_fuzzer.cpp \
  src/rpm/rpm_format.cpp \
  -o "$OUT/flitzzip_rpm_header_fuzzer" \
  "$LIB_FUZZING_ENGINE"

build_lzma_sdk_objects "$OUT/lzma-sdk-objects" > "$OUT/lzma-sdk-objects.list"
mapfile -t LZMA_SDK_OBJECTS < "$OUT/lzma-sdk-objects.list"
build_miniz_objects "$MINIZ_SOURCE" "$OUT/miniz-objects" > "$OUT/miniz-objects.list"
mapfile -t MINIZ_OBJECTS < "$OUT/miniz-objects.list"
LZMA_SDK_OBJECTS+=("$OUT/miniz-objects/miniz_tinfl.o")
LZMA_CRC_OBJECTS=(
  "$OUT/lzma-sdk-objects/7zCrc.o"
  "$OUT/lzma-sdk-objects/7zCrcOpt.o"
  "$OUT/lzma-sdk-objects/CpuArch.o"
)
CHECKSUM_OBJECT="$OUT/flitzzip-checksum.o"
"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" -c src/core/checksum.cpp -o "$CHECKSUM_OBJECT"
"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/sevenzip_fuzzer.cpp \
  src/sevenzip/sevenzip_adapter.cpp \
  "$CHECKSUM_OBJECT" \
  "${CORE_OBJECTS[@]}" \
  "${LZMA_SDK_OBJECTS[@]}" \
  -o "$OUT/flitzzip_sevenzip_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/lzma_fuzzer.cpp \
  src/lzma/lzma_adapter.cpp \
  "${CORE_OBJECTS[@]}" \
  "${LZMA_SDK_OBJECTS[@]}" \
  -o "$OUT/flitzzip_lzma_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/lzip_fuzzer.cpp \
  src/lzip/lzip_adapter.cpp \
  src/lzip/lzip_stream.cpp \
  "$CHECKSUM_OBJECT" \
  "${CORE_OBJECTS[@]}" \
  "${LZMA_SDK_OBJECTS[@]}" \
  -o "$OUT/flitzzip_lzip_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/arj_fuzzer.cpp \
  src/arj/arj_adapter.cpp \
  "$CHECKSUM_OBJECT" \
  "${CORE_OBJECTS[@]}" \
  "${LZMA_CRC_OBJECTS[@]}" \
  -o "$OUT/flitzzip_arj_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/arc_fuzzer.cpp \
  src/arc/arc_adapter.cpp \
  "${CORE_OBJECTS[@]}" \
  -o "$OUT/flitzzip_arc_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/macbinary_fuzzer.cpp \
  src/macbinary/macbinary_adapter.cpp \
  "${CORE_OBJECTS[@]}" \
  -o "$OUT/flitzzip_macbinary_fuzzer" \
  "$LIB_FUZZING_ENGINE"

build_lhasa_objects "$OUT/lhasa-objects" > "$OUT/lhasa-objects.list"
mapfile -t LHASA_OBJECTS < "$OUT/lhasa-objects.list"
"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
  fuzz/lha_fuzzer.cpp \
  src/lha/lha_adapter.cpp \
  "${CORE_OBJECTS[@]}" \
  "${LHASA_OBJECTS[@]}" \
  -o "$OUT/flitzzip_lha_fuzzer" \
  "$LIB_FUZZING_ENGINE"

MINIZ_CRC_OBJECT="$OUT/flitzzip-miniz-checksum.o"
"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" -I"$MINIZ_SOURCE" \
  -c src/core/miniz_checksum.cpp -o "$MINIZ_CRC_OBJECT"
build_core_objects "$OUT/miniz-core-objects" -I"$MINIZ_SOURCE" > "$OUT/miniz-core-objects.list"
mapfile -t MINIZ_CORE_OBJECTS < "$OUT/miniz-core-objects.list"
"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" -I"$MINIZ_SOURCE" \
  fuzz/cpio_fuzzer.cpp \
  src/cpio/cpio_adapter.cpp \
  src/core/archive_name_encoding.cpp \
  src/gzip/gzip_stream.cpp \
  "${MINIZ_CORE_OBJECTS[@]}" \
  "${MINIZ_OBJECTS[@]}" \
  "$MINIZ_CRC_OBJECT" "$CHECKSUM_OBJECT" "${LZMA_CRC_OBJECTS[@]}" \
  -o "$OUT/flitzzip_cpio_fuzzer" \
  "$LIB_FUZZING_ENGINE"

"$CXX" "${CXX_FLAGS[@]}" "${COMMON_FLAGS[@]}" -I"$MINIZ_SOURCE" \
  fuzz/xar_fuzzer.cpp \
  src/xar/xar_adapter.cpp \
  "${MINIZ_CORE_OBJECTS[@]}" \
  "${MINIZ_OBJECTS[@]}" \
  "$MINIZ_CRC_OBJECT" "$CHECKSUM_OBJECT" "${LZMA_CRC_OBJECTS[@]}" \
  -o "$OUT/flitzzip_xar_fuzzer" \
  "$LIB_FUZZING_ENGINE"

cp fuzz/flitzzip.dict "$OUT/flitzzip_archive_index_fuzzer.dict"
cp fuzz/flitzzip_rans_block_fuzzer.dict "$OUT/flitzzip_rans_block_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_path_safety_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_cpio_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_ar_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_iso_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_cab_header_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_rpm_header_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_sevenzip_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_lzma_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_lzip_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_lha_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_xar_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_arj_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_arc_fuzzer.dict"
cp fuzz/flitzzip.dict "$OUT/flitzzip_macbinary_fuzzer.dict"
cp fuzz/*.options "$OUT/"
python3 tools/rans_fuzz_corpus.py "$OUT/flitzzip_rans_block_fuzzer_seed_corpus.zip"

# Independent valid framing ensures a new target reaches member parsing immediately, including hosted runs.
python3 - "$OUT/flitzzip_ar_fuzzer_seed_corpus.zip" <<'PY'
from pathlib import Path
import sys
import zipfile
# Purpose: Frame independent AR seeds. Inputs: Header name and payload bytes. Outputs: Complete padded member.
def member(name, payload):
    assert len(name) <= 16
    header = (name.ljust(16) + b'0'.ljust(12) + b'0'.ljust(6) + b'0'.ljust(6)
              + b'100644'.ljust(8) + str(len(payload)).encode().ljust(10) + b'`\n')
    assert len(header) == 60
    return header + payload + (b'\n' if len(payload) % 2 else b'')
magic = b'!<arch>\n'
seeds = {
    'empty.ar': magic,
    'ordinary.ar': magic + member(b'first.txt/', b'first') + member(b'second.txt/', b'second'),
    'gnu.ar': magic + member(b'//', b'long member name.txt/\n') + member(b'/0', b'GNU payload'),
    'bsd.ar': magic + member(b'#1/16', b'__.SYMDEF' + b'\0' * 7) + member(b'last.txt/', b'BSD payload'),
}
with zipfile.ZipFile(Path(sys.argv[1]), 'w', compression=zipfile.ZIP_DEFLATED) as archive:
    for name, data in seeds.items():
        archive.writestr(zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0)), data)
PY

for target in \
  flitzzip_archive_index_fuzzer \
  flitzzip_rans_block_fuzzer \
  flitzzip_path_safety_fuzzer \
  flitzzip_cpio_fuzzer \
  flitzzip_ar_fuzzer \
  flitzzip_iso_fuzzer \
  flitzzip_cab_header_fuzzer \
  flitzzip_rpm_header_fuzzer \
  flitzzip_sevenzip_fuzzer \
  flitzzip_lzma_fuzzer \
  flitzzip_lzip_fuzzer \
  flitzzip_lha_fuzzer \
  flitzzip_xar_fuzzer \
  flitzzip_arj_fuzzer \
  flitzzip_arc_fuzzer \
  flitzzip_macbinary_fuzzer
do
  test -x "$OUT/$target"
done
