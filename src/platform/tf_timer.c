#include "platform/tf_timer.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

void tf_timer_init(tf_timer* timer) {
    if (!timer) {
        return;
    }
    LARGE_INTEGER f = {0};
    LARGE_INTEGER now = {0};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&now);
    timer->freq = f.QuadPart > 0 ? f.QuadPart : 1LL;
    timer->last_ticks = now.QuadPart;
}

double tf_timer_tick_sec(tf_timer* timer) {
    if (!timer) {
        return 0.0;
    }
    LARGE_INTEGER now = {0};
    QueryPerformanceCounter(&now);
    const double dt = (double)(now.QuadPart - timer->last_ticks) / (double)timer->freq;
    timer->last_ticks = now.QuadPart;
    return dt;
}

double tf_timer_now_sec(const tf_timer* timer) {
    if (!timer) {
        return 0.0;
    }
    LARGE_INTEGER now = {0};
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)timer->freq;
}
