# Resolve display and numeric package versions for the build and script-mode
# tests. A nonnumeric SemVer identifier may begin with digits, including leading
# zeros.
set(_flitzzip_version_number "(0|[1-9][0-9]*)")
set(_flitzzip_version_identifier "(0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*)")
string(
  CONCAT
    FLITZZIP_PACKAGE_VERSION_REGEX
    "^${_flitzzip_version_number}\\.${_flitzzip_version_number}\\."
    "${_flitzzip_version_number}"
    "(-${_flitzzip_version_identifier}(\\.${_flitzzip_version_identifier})*)?$")
if(NOT FLITZZIP_PACKAGE_VERSION MATCHES "${FLITZZIP_PACKAGE_VERSION_REGEX}")
  message(
    FATAL_ERROR
      "FLITZZIP_PACKAGE_VERSION must be SemVer without build metadata, "
      "for example 0.1.0 or 0.1.0-beta.1.")
endif()
set(FLITZZIP_PACKAGE_VERSION_MAJOR "${CMAKE_MATCH_1}")
set(FLITZZIP_PACKAGE_VERSION_MINOR "${CMAKE_MATCH_2}")
set(FLITZZIP_PACKAGE_VERSION_PATCH "${CMAKE_MATCH_3}")
string(
  CONCAT FLITZZIP_PACKAGE_NUMERIC_VERSION "${FLITZZIP_PACKAGE_VERSION_MAJOR}."
         "${FLITZZIP_PACKAGE_VERSION_MINOR}."
         "${FLITZZIP_PACKAGE_VERSION_PATCH}")
