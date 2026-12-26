#pragma once

#include <windows.h>

namespace asterui {

// Monotonic millisecond clock shared by the input hook, the CEF UI thread and
// the render thread so latency probes can compare timestamps across threads.
inline double NowMs() {
    static const double scale = []() {
        LARGE_INTEGER frequency = {};
        QueryPerformanceFrequency(&frequency);
        return frequency.QuadPart > 0
            ? 1000.0 / static_cast<double>(frequency.QuadPart)
            : 0.001;
    }();
    LARGE_INTEGER counter = {};
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) * scale;
}

}  // namespace asterui
