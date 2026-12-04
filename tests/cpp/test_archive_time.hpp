#pragma once

#include <chrono>
#include <filesystem>

namespace flitzzip_test {

// Purpose: Build an independent filesystem timestamp fixture from a Unix-clock instant.
// Inputs: `instant` is a UTC system-clock date with the requested test precision.
// Outputs: Returns the corresponding time in the native filesystem clock's duration.
template <typename Duration> std::filesystem::file_time_type filesystem_time(std::chrono::sys_time<Duration> instant) {
    using FileTime = std::filesystem::file_time_type;
#if defined(_MSVC_STL_VERSION)
    // Apply the 1601 epoch shift at the native tick precision so fine durations cannot overflow during the conversion.
    const auto native_precision = std::chrono::floor<FileTime::duration>(instant);
    const auto converted = std::chrono::clock_cast<FileTime::clock>(native_precision);
#else
    const auto converted = FileTime::clock::from_sys(instant);
#endif
    return std::chrono::time_point_cast<FileTime::duration>(converted);
}

}  // namespace flitzzip_test
