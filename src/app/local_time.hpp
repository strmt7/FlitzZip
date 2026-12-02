#pragma once

#include <chrono>
#include <cstdint>
#include <windows.h>

namespace flitzzip::app {

// Convert an event's UTC instant using Windows' rules for that date. An omitted zone follows the current user.
// Named dynamic zones have year-specific Windows records. Static and unnamed zones carry their own transition dates.
inline bool local_event_time(std::chrono::system_clock::time_point timestamp, SYSTEMTIME& local,
                             const DYNAMIC_TIME_ZONE_INFORMATION* zone = nullptr) {
    using FileTimeTicks = std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>;
    constexpr std::int64_t unix_epoch_ticks = 116444736000000000;
    const auto since_unix_epoch = std::chrono::floor<FileTimeTicks>(timestamp.time_since_epoch()).count();
    if (since_unix_epoch < -unix_epoch_ticks) {
        return false;
    }
    ULARGE_INTEGER ticks{};
    ticks.QuadPart = static_cast<ULONGLONG>(since_unix_epoch) + unix_epoch_ticks;
    const FILETIME file_time{ticks.LowPart, ticks.HighPart};
    SYSTEMTIME utc{};
    if (!FileTimeToSystemTime(&file_time, &utc)) {
        return false;
    }
    DYNAMIC_TIME_ZONE_INFORMATION current{};
    if (!zone) {
        if (GetDynamicTimeZoneInformation(&current) == TIME_ZONE_ID_INVALID) {
            return false;
        }
        zone = &current;
    }
    if (zone->TimeZoneKeyName[0] && !zone->DynamicDaylightTimeDisabled) {
        return SystemTimeToTzSpecificLocalTimeEx(zone, &utc, &local) != FALSE;
    }
    TIME_ZONE_INFORMATION rules{};
    rules.Bias = zone->Bias;
    rules.StandardBias = zone->StandardBias;
    rules.StandardDate = zone->StandardDate;
    rules.DaylightBias = zone->DaylightBias;
    rules.DaylightDate = zone->DaylightDate;
    return SystemTimeToTzSpecificLocalTime(&rules, &utc, &local) != FALSE;
}

}  // namespace flitzzip::app
