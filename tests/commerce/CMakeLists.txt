cmake_minimum_required(VERSION 3.22)

# Standalone or explicitly enrolled test-only target. No Store API, product
# dependency, activation, packaging or install action is introduced.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(FlitzStoreEntitlementControls LANGUAGES CXX)
  enable_testing()
endif()

get_filename_component(FLITZ_ENTITLEMENT_ROOT
                       "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

add_executable(
  flitz_store_entitlement_gate_tests
  "${FLITZ_ENTITLEMENT_ROOT}/tests/store_entitlement_gate_tests.cpp")
target_include_directories(
  flitz_store_entitlement_gate_tests
  PRIVATE "${FLITZ_ENTITLEMENT_ROOT}/include/flitz/commerce")
set_target_properties(
  flitz_store_entitlement_gate_tests
  PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

if(MSVC)
  target_compile_options(flitz_store_entitlement_gate_tests
                         PRIVATE /W4 /WX /permissive- /EHsc)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
  target_compile_options(flitz_store_entitlement_gate_tests
                         PRIVATE -Wall -Wextra -Wpedantic -Werror)
else()
  message(FATAL_ERROR "Entitlement control compiler is not qualified")
endif()

add_test(NAME flitz_store_entitlement_gate
         COMMAND flitz_store_entitlement_gate_tests)
set_tests_properties(flitz_store_entitlement_gate
                     PROPERTIES TIMEOUT 20 LABELS correctness)

# Separate original feature-admission policy controls. No Store API, product
# implementation, install action, customer license or catalog is introduced.
add_executable(
  flitz_store_feature_policy_tests
  "${FLITZ_ENTITLEMENT_ROOT}/tests/store_feature_policy_tests.cpp")
target_include_directories(
  flitz_store_feature_policy_tests
  PRIVATE "${FLITZ_ENTITLEMENT_ROOT}/include/flitz/commerce")
set_target_properties(
  flitz_store_feature_policy_tests
  PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

if(MSVC)
  target_compile_options(flitz_store_feature_policy_tests
                         PRIVATE /W4 /WX /permissive- /EHsc)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
  target_compile_options(flitz_store_feature_policy_tests
                         PRIVATE -Wall -Wextra -Wpedantic -Werror)
else()
  message(FATAL_ERROR "Feature policy control compiler is not qualified")
endif()

add_test(NAME flitz_store_feature_policy
         COMMAND flitz_store_feature_policy_tests)
set_tests_properties(flitz_store_feature_policy
                     PROPERTIES TIMEOUT 20 LABELS correctness)

# Separate original provider-owner lifecycle controls with synthetic workers.
# Threads is a test-only build dependency, not a Store or product dependency.
find_package(Threads REQUIRED)
add_executable(
  flitz_store_provider_owner_model_tests
  "${FLITZ_ENTITLEMENT_ROOT}/tests/store_provider_owner_model_tests.cpp")
target_include_directories(
  flitz_store_provider_owner_model_tests
  PRIVATE "${FLITZ_ENTITLEMENT_ROOT}/include/flitz/commerce")
target_link_libraries(flitz_store_provider_owner_model_tests
                      PRIVATE Threads::Threads)
set_target_properties(
  flitz_store_provider_owner_model_tests
  PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

if(MSVC)
  target_compile_options(flitz_store_provider_owner_model_tests
                         PRIVATE /W4 /WX /permissive- /EHsc)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
  target_compile_options(flitz_store_provider_owner_model_tests
                         PRIVATE -Wall -Wextra -Wpedantic -Werror)
else()
  message(FATAL_ERROR "Provider owner control compiler is not qualified")
endif()

add_test(NAME flitz_store_provider_owner_model
         COMMAND flitz_store_provider_owner_model_tests)
set_tests_properties(flitz_store_provider_owner_model
                     PROPERTIES TIMEOUT 20 LABELS correctness)

# Separate original Store entitlement transport adapter controls.
# Test-only Threads dependency; no Store SDK or product linkage.
add_executable(
  flitz_store_entitlement_adapter_r0_tests
  "${FLITZ_ENTITLEMENT_ROOT}/tests/store_entitlement_adapter_r0_tests.cpp")
target_include_directories(
  flitz_store_entitlement_adapter_r0_tests
  PRIVATE "${FLITZ_ENTITLEMENT_ROOT}/include/flitz/commerce")
target_link_libraries(flitz_store_entitlement_adapter_r0_tests
                      PRIVATE Threads::Threads)
set_target_properties(
  flitz_store_entitlement_adapter_r0_tests
  PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

if(MSVC)
  target_compile_options(flitz_store_entitlement_adapter_r0_tests
                         PRIVATE /W4 /WX /permissive- /EHsc)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
  target_compile_options(flitz_store_entitlement_adapter_r0_tests
                         PRIVATE -Wall -Wextra -Wpedantic -Werror)
else()
  message(FATAL_ERROR "Entitlement adapter control compiler is not qualified")
endif()

add_test(NAME flitz_store_entitlement_adapter_r0
         COMMAND flitz_store_entitlement_adapter_r0_tests)
set_tests_properties(flitz_store_entitlement_adapter_r0
                     PROPERTIES TIMEOUT 20 LABELS correctness)

# Optional original product-operation admission controls. No product feature
# lock, Store SDK, entitlement acquisition or installation is introduced.
option(FLITZ_ENABLE_STORE_PRODUCT_OPERATION_R0_TESTS
       "Enable isolated product-operation admission controls" OFF)

if(FLITZ_ENABLE_STORE_PRODUCT_OPERATION_R0_TESTS)
  add_executable(
    flitz_store_product_operation_policy_r0_tests
    "${FLITZ_ENTITLEMENT_ROOT}/tests/store_product_operation_policy_r0_tests.cpp")
  target_include_directories(
    flitz_store_product_operation_policy_r0_tests
    PRIVATE "${FLITZ_ENTITLEMENT_ROOT}/include/flitz/commerce")
  target_link_libraries(flitz_store_product_operation_policy_r0_tests
                        PRIVATE Threads::Threads)
  set_target_properties(
    flitz_store_product_operation_policy_r0_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

  if(MSVC)
    target_compile_options(flitz_store_product_operation_policy_r0_tests
                           PRIVATE /W4 /WX /permissive- /EHsc)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(flitz_store_product_operation_policy_r0_tests
                           PRIVATE -Wall -Wextra -Wpedantic -Werror)
  else()
    message(FATAL_ERROR "Product operation control compiler is not qualified")
  endif()

  add_test(NAME flitz_store_product_operation_policy_r0
           COMMAND flitz_store_product_operation_policy_r0_tests)
  set_tests_properties(flitz_store_product_operation_policy_r0
                       PROPERTIES TIMEOUT 20 LABELS correctness)
endif()
