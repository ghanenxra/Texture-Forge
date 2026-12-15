#include "platform/HighResTimer.hpp"

#include <Windows.h>

namespace tf::platform {

HighResTimer::HighResTimer() {
    LARGE_INTEGER f{};
    LARGE_INTEGER now{};
    ::QueryPerformanceFrequency(&f);
    ::QueryPerformanceCounter(&now);
    freq_ = f.QuadPart > 0 ? f.QuadPart : 1;
    start_ = now.QuadPart;
    prev_ = now.QuadPart;
}

double HighResTimer::tick() {
    LARGE_INTEGER now{};
    ::QueryPerformanceCounter(&now);
    const double dt = static_cast<double>(now.QuadPart - prev_) / static_cast<double>(freq_);
    prev_ = now.QuadPart;
    return dt;
}

double HighResTimer::elapsed_seconds() const noexcept {
    LARGE_INTEGER now{};
    ::QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart - start_) / static_cast<double>(freq_);
}

} // namespace tf::platform
