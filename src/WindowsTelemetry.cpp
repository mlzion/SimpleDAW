// SPDX-License-Identifier: AGPL-3.0-only
#include "WindowsTelemetry.h"
#include <bit>
#include <windows.h>
#include <psapi.h>

namespace windowsTelemetry
{
double processSeconds()
{
    FILETIME created {}, exited {}, kernel {}, user {};
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
        return -1;

    const auto ticks = [](FILETIME t) {
        return (static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime;
    };
    return static_cast<double>(ticks(kernel) + ticks(user)) * 1.0e-7;
}

int processorCount()
{
    DWORD_PTR processMask {}, systemMask {};
    if (GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask) && processMask != 0)
        return std::popcount(processMask);

    SYSTEM_INFO info {};
    GetSystemInfo(&info);
    return static_cast<int>(info.dwNumberOfProcessors);
}

long long peakWorkingSetKiB()
{
    PROCESS_MEMORY_COUNTERS counters {};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return -1;
    return static_cast<long long>(counters.PeakWorkingSetSize / 1024);
}
}
