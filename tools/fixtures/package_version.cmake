# Check the numeric core that the production build passes to CPack.
cmake_minimum_required(VERSION 3.24)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/FlitzZipPackageVersion.cmake")
if(NOT FLITZZIP_PACKAGE_NUMERIC_VERSION STREQUAL EXPECTED_NUMERIC_VERSION)
  message(FATAL_ERROR "Expected numeric version ${EXPECTED_NUMERIC_VERSION}, "
                      "got ${FLITZZIP_PACKAGE_NUMERIC_VERSION}")
endif()
