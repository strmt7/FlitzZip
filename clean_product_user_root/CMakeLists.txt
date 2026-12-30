cmake_minimum_required(VERSION 3.25)
# Independent original user-root and CLI routing contracts. No legacy or
# native target, no driver, no OS bridge and no default product dependency.
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR OR
   NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "Clean user-root contracts must be top level")
endif()
# A Windows native source/output/stock launcher is not qualified here.
if(CMAKE_HOST_WIN32)
  message(FATAL_ERROR "Clean user-root Windows launcher not admitted")
endif()
get_filename_component(user_root_src "${CMAKE_CURRENT_SOURCE_DIR}" REALPATH)
get_filename_component(user_root_out "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
get_filename_component(user_root_repo "${user_root_src}/.." REALPATH)
get_filename_component(user_root_raw "${user_root_repo}/clean_product" REALPATH)
get_filename_component(user_root_create
  "${user_root_repo}/clean_product_create" REALPATH)
cmake_path(IS_PREFIX user_root_repo "${user_root_out}" NORMALIZE below_repo)
cmake_path(IS_PREFIX user_root_out "${user_root_repo}" NORMALIZE above_repo)
if(below_repo OR above_repo OR
   NOT user_root_src STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT user_root_out STREQUAL CMAKE_CURRENT_BINARY_DIR OR
   NOT user_root_raw STREQUAL "${user_root_repo}/clean_product" OR
   NOT user_root_create STREQUAL "${user_root_repo}/clean_product_create")
  message(FATAL_ERROR "Use a separately admitted external build directory")
endif()
# Refuse explicit project/toolchain/include injection before either literal
# project call. The external launcher must additionally prove fresh cache,
# command line, environment, tool identities and full stock closure.
foreach(injection IN ITEMS
    CMAKE_TOOLCHAIN_FILE CMAKE_PROJECT_INCLUDE CMAKE_PROJECT_INCLUDE_BEFORE
    CMAKE_PROJECT_TOP_LEVEL_INCLUDES
    CMAKE_PROJECT_FlitzZipCleanUserRoot_INCLUDE
    CMAKE_PROJECT_FlitzZipCleanUserRoot_INCLUDE_BEFORE
    CMAKE_USER_MAKE_RULES_OVERRIDE CMAKE_USER_MAKE_RULES_OVERRIDE_CXX
    CMAKE_MODULE_PATH CMAKE_CXX_COMPILER_LAUNCHER CMAKE_CXX_LINKER_LAUNCHER
    CMAKE_CXX_COMPILER_ARG1 CMAKE_SYSROOT CMAKE_SYSROOT_COMPILE
    CMAKE_SYSROOT_LINK
    CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES CMAKE_CXX_STANDARD_LIBRARIES
    CMAKE_PREFIX_PATH CMAKE_PROGRAM_PATH CMAKE_FIND_ROOT_PATH
    CMAKE_CXX_FLAGS_INIT CMAKE_EXE_LINKER_FLAGS_INIT
    CMAKE_CXX_FLAGS CMAKE_EXE_LINKER_FLAGS
    CMAKE_STATIC_LINKER_FLAGS CMAKE_STATIC_LINKER_FLAGS_INIT)
  if(NOT "${${injection}}" STREQUAL "")
    message(FATAL_ERROR
      "No supplied project or toolchain injection is admitted")
  endif()
endforeach()

option(FLITZZIP_BUILD_CLEAN_USER_ROOT_SESSION
  "Build independent clean user-root and CLI neutral contracts" OFF)
if(NOT FLITZZIP_BUILD_CLEAN_USER_ROOT_SESSION)
  # A literal project with no languages suppresses CMake's implicit C/C++
  # project at the top level and admits no compiler discovery.
  project(FlitzZipCleanUserRoot LANGUAGES NONE)
  return()
endif()

if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux"
   OR NOT CMAKE_GENERATOR STREQUAL "Ninja"
   OR NOT "${CMAKE_GENERATOR_PLATFORM}" STREQUAL ""
   OR NOT "${CMAKE_GENERATOR_TOOLSET}" STREQUAL ""
   OR NOT "${CMAKE_GENERATOR_INSTANCE}" STREQUAL "")
  message(FATAL_ERROR "Select the exact GNU/Linux Ninja research route")
endif()
foreach(role IN ITEMS
    CMAKE_CXX_COMPILER CMAKE_MAKE_PROGRAM CMAKE_LINKER CMAKE_AR CMAKE_RANLIB)
  if(NOT IS_ABSOLUTE "${${role}}")
    message(FATAL_ERROR "Explicit absolute admitted tool path required")
  endif()
  get_filename_component(role_canonical "${${role}}" REALPATH)
  if(NOT role_canonical STREQUAL "${${role}}"
     OR IS_SYMLINK "${${role}}"
     OR NOT EXISTS "${${role}}"
     OR IS_DIRECTORY "${${role}}")
    message(FATAL_ERROR "Exact canonical ordinary tool path required")
  endif()
endforeach()

# These are the exact separately tested conventional roles. A changed role
# must be requalified; this does not establish same-held native identity.
function(clean_user_root_require_exact_role name extent digest)
  set(role_path "${user_root_repo}/${name}")
  get_filename_component(role_canonical "${role_path}" REALPATH)
  if(NOT role_canonical STREQUAL role_path
     OR IS_SYMLINK "${role_path}"
     OR NOT EXISTS "${role_path}"
     OR IS_DIRECTORY "${role_path}")
    message(FATAL_ERROR "Exact ordinary clean-user-root source role required")
  endif()
  file(SIZE "${role_path}" role_extent)
  file(SHA256 "${role_path}" role_digest)
  if(NOT role_extent EQUAL extent OR NOT role_digest STREQUAL digest)
    message(FATAL_ERROR "Source changed; requalification required")
  endif()
endfunction()
clean_user_root_require_exact_role(
  "clean_product/flzip_raw_multi.cpp"
  15362 "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1")
clean_user_root_require_exact_role(
  "clean_product/flzip_raw_multi.hpp"
  2451 "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847")
clean_user_root_require_exact_role(
  "clean_product_create/flzip_raw_create.cpp"
  2195 "f758e1873c906c23d2cfef1180876f7e90e9a60ad3cde0bb3fc6eccf0e1d91cd")
clean_user_root_require_exact_role(
  "clean_product_create/flzip_raw_create.hpp"
  8078 "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3")
clean_user_root_require_exact_role(
  "clean_product_create/flzip_raw_create_controller.hpp"
  20703 "951ce679e74d1311b5c12d0e136ade23a825b9dc8d77d63f45f7d53f98bcf6d8")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_clean_cli.cpp"
  25431 "0c668e7b614c1ff6954c7c3d85bc9100fbb01950513aa46be97ee2e64d82e220")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_clean_cli.hpp"
  9659 "edb5d5fb68091f94f7d6ae178a7b989c67bfa85de7cbefe42b2e37e3d3df4d78")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_clean_cli_contract.cpp"
  114901 "30cfa14fa8577d6ec5addc1b548e6f7d6fb096153b53affff5fa662a2a7a546c")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_complete_archive_hash_contract.cpp"
  7096 "1d38071c8576a37084e6ca81773e1362f7f2f967978bc1769750f53b38d7aeb2")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_create_handoff.cpp"
  23916 "ee47a2ecd486124a126f8c431541605ee2bfa9b90b0f61924455ede8dfd30bcb")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_create_handoff.hpp"
  8899 "548283c29159d051b0601e9b215847dd155a17faa60211066d5b4c4b29527343")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_create_handoff_contract.cpp"
  62782 "319fbe7fa4a8b49351ff3140ec2d7d323d8afb336aa10a4c632b555fb5dd1746")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_join_fixture.hpp"
  38972 "61c02b53073564f42871930a66040958a418b7a3a0713745a3d7e3f1588abd29")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_join_records.cpp"
  6539 "2c2b488ce2e983d5ab761163ad8957cb190d68d7654ce20f40589a2f9fa0c241")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_join_records.hpp"
  3213 "5bdcc69ec83fac3d4fe494ca8714d6074a980a3939b18b6ff5e21c539ca3eea6")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_join_records_contract.cpp"
  13636 "b0f2d03432b4efa54c8d8ab63cc95c70b20991dfdf671f5f0a981ac0f27bcb5b")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_backend.cpp"
  43833 "74db91f437239376c2d80e1d5ed1fb171e1b20a85e2f07fe1e6468f584988ed4")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp"
  12929 "cf0f060cb3fb89b6a3aa975fc5b2bc18061efc19870f5fddff443c27dd7b07e4")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_backend_contract.cpp"
  43845 "897e4b7a8c68af78036198d3226dabbbba95130e0623f5fdc71531b6b68838d5")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_records.cpp"
  30088 "91598c7cc44877643e1b31d22d90a17a11a79de6f1a8ac1745c7f56dd6a92570")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_records.hpp"
  10633 "5116ac22663b4fe6fc6e180b46d8c45066c3b46e77e7495f9253fd0b7d00133b")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_native_adapter_records_contract.cpp"
  49106 "c277af37c3cc67f4ec02f0a3d37e169bdf5ac1de2767ac8f91bd1a5692665b97")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_output_stage.cpp"
  27304 "977cdeb7b11c6b6d23e9805ba0d1b8ca5a523af273b5d9a7a0b0e1ae0c15d033")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_output_stage.hpp"
  10758 "57ac8c0754c25b6302f667da6d238146283beb64f0c9aca9e4fe7d438d212e29")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_output_stage_contract.cpp"
  45577 "aaf7abbfe59d1ef35f39b781814128d0e02557e9b2c8d1283d807ccdcf60480d")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot.cpp"
  29915 "054d8e92c730fdee7a6c445066166f6dafc5bb0f1b826078dcf8e8da84abebaf")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot.hpp"
  16277 "3f071a72e8c9c1d503b04a259d01a3445e767bd7c568dcd04f47a5478c8d104d")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_contract.cpp"
  26208 "66a5fec8f23a64fdca6dcc56f327ba35b088de350da7918a8dc7a9466185b013")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.cpp"
  31855 "933e2e5c5cb0362c6b5f19c6413305f991b5be4567d749502b8d53f35f55abd9")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp"
  569 "867aa3f9b66e285088bfa4a31567755de782bf7fb66ba834db5152df3e4fb0b1")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.cpp"
  123531 "66c11c8e2887787ec34055ef07f51fdf0e4313add426f8166636dc8e381d347d")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp"
  647 "19d4bba7384613dddf278573f880d20f555ef425c666b48f29be9486b47954f2")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.cpp"
  49568 "7a07616654f6e61881610c6622080e2c1d0ae31bc58b64e7ad83f32571aa7dea")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp"
  618 "3f46ef3cab0baae36f224f6af69f5bd07fc3933d49e200504f0e467c35daa62c")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.cpp"
  25065 "34c34f6165e422a910fcb8858facc470787d7c0a906785676fd954b4cf95a670")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp"
  654 "f0e34fb66da30f97e4188138f97a638ddc7d1dac1337d0fdd7feaa1dd5e97e1f")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_source_borrow.cpp"
  18032 "93ed5c1520fa8fe997090c3feee29c43ebfffc306ec861fca5a55869020a29ad")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_source_borrow.hpp"
  4822 "1e4174d449f897646e233c757c165b3038b0acc3235e4c1dcfbbf675afe311aa")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_source_borrow_contract.cpp"
  30675 "ce5a14a49ce111471a6cabf8febe4b7cae581041c2feb390ce0cea2accf0c9d3")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_source_roster_contract.cpp"
  94510 "c532a10d0d0f2d04a78e77df321c463e59b6ad2dd240fa92f6a4550206c3edd9")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_win32_records.cpp"
  11019 "d0796165a6359e3cfeec7b9099fc27d23f35c30c483af65cefdfa5831052ae8a")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_win32_records.hpp"
  2729 "835b58dc4266151ce3806c55b6e5d9ad67772733211bbfbc2d1b275644b2f256")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_win32_records_contract.cpp"
  27641 "cb617a0b12244ef259fb250919d935c6073f25de720ce4f832dc7374cece6dab")

clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_archive_read_profile_contract.cpp"
  18647 "18fb25bc321e16bd69c90be55c758cc1baca4cbe5b8775565020af02db37479c")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_archive_reader.cpp"
  30340 "d6acd7b31c0acf7b417276ed6f2dc264fead0086475f8b9daceb805881bc2de1")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_archive_reader.hpp"
  6279 "f9b9dae0cbfc765c3ed0a658ee31f3246ce3fde123a58217600115936fed32d8")
clean_user_root_require_exact_role(
  "clean_product_user_root/flzip_user_root_archive_reader_contract.cpp"
  38032 "a1ad0cad8178b6c603cc43f8d4802eaa42b37244d9dd5b5492e8de74840fcd29")

project(FlitzZipCleanUserRoot LANGUAGES NONE)
enable_language(CXX)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"
   OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
   OR NOT CMAKE_CXX_COMPILER_VERSION VERSION_EQUAL "14.2.0"
   OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
   OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$"
   OR CMAKE_CROSSCOMPILING OR CMAKE_CONFIGURATION_TYPES
   OR NOT CMAKE_BUILD_TYPE STREQUAL ""
   OR NOT CMAKE_CXX_FLAGS STREQUAL "" OR NOT CMAKE_EXE_LINKER_FLAGS STREQUAL ""
   OR NOT CMAKE_STATIC_LINKER_FLAGS STREQUAL ""
   OR CMAKE_INTERPROCEDURAL_OPTIMIZATION)
  message(FATAL_ERROR "Select separate exact x64 GNU/Linux research tools")
endif()
enable_testing()

add_library(flitzzip_clean_user_root_snapshot STATIC
  flzip_user_root_snapshot.cpp flzip_user_root_snapshot.hpp)
target_compile_features(flitzzip_clean_user_root_snapshot PUBLIC cxx_std_20)
target_include_directories(flitzzip_clean_user_root_snapshot PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}" "${user_root_raw}")
add_library(flitzzip_clean_user_root_win32_records STATIC
  flzip_user_root_win32_records.cpp flzip_user_root_win32_records.hpp)
target_link_libraries(flitzzip_clean_user_root_win32_records PUBLIC
  flitzzip_clean_user_root_snapshot)
add_library(flitzzip_clean_user_root_native_records STATIC
  flzip_user_root_native_adapter_records.cpp
  flzip_user_root_native_adapter_records.hpp)
target_link_libraries(flitzzip_clean_user_root_native_records PUBLIC
  flitzzip_clean_user_root_win32_records)
add_library(flitzzip_clean_user_root_session STATIC
  flzip_user_root_native_adapter_backend.cpp
  flzip_user_root_native_adapter_backend.hpp)
target_link_libraries(flitzzip_clean_user_root_session PUBLIC
  flitzzip_clean_user_root_native_records)
add_library(flitzzip_clean_user_root_source_borrow STATIC
  flzip_user_root_source_borrow.cpp flzip_user_root_source_borrow.hpp
  "${user_root_create}/flzip_raw_create.hpp")
target_include_directories(flitzzip_clean_user_root_source_borrow PUBLIC
  "${user_root_create}")
target_link_libraries(flitzzip_clean_user_root_source_borrow PUBLIC
  flitzzip_clean_user_root_session)
add_library(flitzzip_clean_user_root_output_stage STATIC
  flzip_user_root_output_stage.cpp flzip_user_root_output_stage.hpp
  "${user_root_create}/flzip_raw_create.hpp")
target_include_directories(flitzzip_clean_user_root_output_stage PUBLIC
  "${user_root_create}")
target_link_libraries(flitzzip_clean_user_root_output_stage PUBLIC
  flitzzip_clean_user_root_native_records)

add_executable(flitzzip_clean_user_root_snapshot_contract
  flzip_user_root_snapshot_contract.cpp
  flzip_user_root_snapshot_lexical_fixture.cpp
  flzip_user_root_snapshot_lexical_fixture.hpp
  flzip_user_root_snapshot_plan_fixture.cpp
  flzip_user_root_snapshot_plan_fixture.hpp
  flzip_user_root_snapshot_positive_fixture.cpp
  flzip_user_root_snapshot_positive_fixture.hpp
  flzip_user_root_snapshot_trace_fixture.cpp
  flzip_user_root_snapshot_trace_fixture.hpp)
target_link_libraries(flitzzip_clean_user_root_snapshot_contract PRIVATE
  flitzzip_clean_user_root_snapshot)
add_executable(flitzzip_clean_user_root_win32_records_contract
  flzip_user_root_win32_records_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_win32_records_contract PRIVATE
  flitzzip_clean_user_root_win32_records)
add_executable(flitzzip_clean_user_root_native_records_contract
  flzip_user_root_native_adapter_records_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_native_records_contract PRIVATE
  flitzzip_clean_user_root_native_records)
add_executable(flitzzip_clean_user_root_session_contract
  flzip_user_root_native_adapter_backend_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_session_contract PRIVATE
  flitzzip_clean_user_root_session)
add_executable(flitzzip_clean_user_root_source_borrow_contract
  flzip_user_root_source_borrow_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_source_borrow_contract PRIVATE
  flitzzip_clean_user_root_source_borrow)
add_executable(flitzzip_clean_user_root_archive_hash_contract
  flzip_complete_archive_hash_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_archive_hash_contract PRIVATE
  flitzzip_clean_user_root_native_records)
add_executable(flitzzip_clean_user_root_source_roster_contract
  flzip_user_root_source_roster_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_source_roster_contract PRIVATE
  flitzzip_clean_user_root_snapshot)
add_executable(flitzzip_clean_user_root_output_stage_contract
  flzip_user_root_output_stage_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_output_stage_contract PRIVATE
  flitzzip_clean_user_root_output_stage)

# The CLI contract uses the existing original bounded raw archive model
# (including its independent fixture writer). No legacy/root CMake import.
add_library(flitzzip_clean_cli_raw_model STATIC
  "${user_root_raw}/flzip_raw_multi.cpp" "${user_root_raw}/flzip_raw_multi.hpp")
target_compile_features(flitzzip_clean_cli_raw_model PUBLIC cxx_std_20)
target_include_directories(flitzzip_clean_cli_raw_model PUBLIC
  "${user_root_raw}")
add_library(flitzzip_clean_cli_dispatch STATIC
  flzip_clean_cli.cpp flzip_clean_cli.hpp)
target_link_libraries(flitzzip_clean_cli_dispatch PUBLIC
  flitzzip_clean_cli_raw_model flitzzip_clean_user_root_snapshot)
add_executable(flitzzip_clean_cli_contract flzip_clean_cli_contract.cpp)
target_link_libraries(flitzzip_clean_cli_contract PRIVATE
  flitzzip_clean_cli_dispatch)

# Composed handoff keeps the previously independent source/output boundaries.
# Only this separately qualified invented route links the original Raw writer.
add_library(flitzzip_clean_user_root_raw_create STATIC
  "${user_root_create}/flzip_raw_create.cpp"
  "${user_root_create}/flzip_raw_create.hpp"
  "${user_root_create}/flzip_raw_create_controller.hpp")
target_include_directories(flitzzip_clean_user_root_raw_create PUBLIC
  "${user_root_create}")
target_link_libraries(flitzzip_clean_user_root_raw_create PUBLIC
  flitzzip_clean_cli_raw_model)
add_library(flitzzip_clean_user_root_join_records STATIC
  flzip_user_root_join_records.cpp flzip_user_root_join_records.hpp
  "${user_root_create}/flzip_raw_create.hpp")
target_include_directories(flitzzip_clean_user_root_join_records PUBLIC
  "${user_root_create}")
target_link_libraries(flitzzip_clean_user_root_join_records PUBLIC
  flitzzip_clean_user_root_native_records)
add_library(flitzzip_clean_user_root_create_handoff STATIC
  flzip_user_root_create_handoff.cpp flzip_user_root_create_handoff.hpp)
target_link_libraries(flitzzip_clean_user_root_create_handoff PUBLIC
  flitzzip_clean_user_root_source_borrow
  flitzzip_clean_user_root_output_stage
  flitzzip_clean_user_root_join_records
  flitzzip_clean_user_root_raw_create)
add_executable(flitzzip_clean_user_root_join_records_contract
  flzip_user_root_join_records_contract.cpp flzip_user_root_join_fixture.hpp)
target_link_libraries(flitzzip_clean_user_root_join_records_contract PRIVATE
  flitzzip_clean_user_root_join_records)
add_executable(flitzzip_clean_user_root_create_handoff_contract
  flzip_user_root_create_handoff_contract.cpp flzip_user_root_join_fixture.hpp)
target_link_libraries(flitzzip_clean_user_root_create_handoff_contract PRIVATE
  flitzzip_clean_user_root_create_handoff)

# The actual read-only archive Backend is portable and receives only
# invented NativeCalls in these contracts. The separate Win32 executable and
# direct SDK bridge never enter this GNU/Linux graph.
add_library(flitzzip_clean_user_root_archive_reader STATIC
  flzip_user_root_archive_reader.cpp flzip_user_root_archive_reader.hpp)
target_link_libraries(flitzzip_clean_user_root_archive_reader PUBLIC
  flitzzip_clean_user_root_native_records flitzzip_clean_cli_dispatch)
add_executable(flitzzip_clean_user_root_archive_read_profile_contract
  flzip_user_root_archive_read_profile_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_archive_read_profile_contract
  PRIVATE
  flitzzip_clean_user_root_native_records flitzzip_clean_cli_dispatch)
add_executable(flitzzip_clean_user_root_archive_reader_contract
  flzip_user_root_archive_reader_contract.cpp)
target_link_libraries(flitzzip_clean_user_root_archive_reader_contract PRIVATE
  flitzzip_clean_user_root_archive_reader)

foreach(target IN ITEMS
    flitzzip_clean_user_root_snapshot
    flitzzip_clean_user_root_win32_records
    flitzzip_clean_user_root_native_records
    flitzzip_clean_user_root_session
    flitzzip_clean_user_root_source_borrow
    flitzzip_clean_user_root_output_stage
    flitzzip_clean_user_root_snapshot_contract
    flitzzip_clean_user_root_win32_records_contract
    flitzzip_clean_user_root_native_records_contract
    flitzzip_clean_user_root_session_contract
    flitzzip_clean_user_root_source_borrow_contract
    flitzzip_clean_user_root_archive_hash_contract
    flitzzip_clean_user_root_source_roster_contract
    flitzzip_clean_user_root_output_stage_contract
    flitzzip_clean_cli_raw_model
    flitzzip_clean_cli_dispatch
    flitzzip_clean_cli_contract
    flitzzip_clean_user_root_raw_create
    flitzzip_clean_user_root_join_records
    flitzzip_clean_user_root_create_handoff
    flitzzip_clean_user_root_join_records_contract
    flitzzip_clean_user_root_create_handoff_contract
    flitzzip_clean_user_root_archive_reader
    flitzzip_clean_user_root_archive_read_profile_contract
    flitzzip_clean_user_root_archive_reader_contract)
  set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Unreviewed clean user-root compiler")
  endif()
endforeach()
add_test(NAME clean_user_root_snapshot_contract
  COMMAND flitzzip_clean_user_root_snapshot_contract)
add_test(NAME clean_user_root_win32_records_contract
  COMMAND flitzzip_clean_user_root_win32_records_contract)
add_test(NAME clean_user_root_native_records_contract
  COMMAND flitzzip_clean_user_root_native_records_contract)
add_test(NAME clean_user_root_session_contract
  COMMAND flitzzip_clean_user_root_session_contract)
add_test(NAME clean_user_root_source_borrow_contract
  COMMAND flitzzip_clean_user_root_source_borrow_contract)
add_test(NAME clean_user_root_archive_hash_contract
  COMMAND flitzzip_clean_user_root_archive_hash_contract)
add_test(NAME clean_user_root_source_roster_contract
  COMMAND flitzzip_clean_user_root_source_roster_contract)
add_test(NAME clean_user_root_output_stage_contract
  COMMAND flitzzip_clean_user_root_output_stage_contract)
add_test(NAME clean_cli_contract COMMAND flitzzip_clean_cli_contract)
add_test(NAME clean_user_root_join_records_contract
  COMMAND flitzzip_clean_user_root_join_records_contract)
add_test(NAME clean_user_root_create_handoff_contract
  COMMAND flitzzip_clean_user_root_create_handoff_contract)
add_test(NAME clean_user_root_archive_read_profile_contract
  COMMAND flitzzip_clean_user_root_archive_read_profile_contract)
add_test(NAME clean_user_root_archive_reader_contract
  COMMAND flitzzip_clean_user_root_archive_reader_contract)
