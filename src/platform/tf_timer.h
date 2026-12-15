#ifndef TF_PLATFORM_TIMER_H
#define TF_PLATFORM_TIMER_H

#include <stdint.h>

typedef struct tf_timer {
    int64_t freq;
    int64_t last_ticks;
} tf_timer;

void tf_timer_init(tf_timer* timer);
double tf_timer_tick_sec(tf_timer* timer);
double tf_timer_now_sec(const tf_timer* timer);

#endif /* TF_PLATFORM_TIMER_H */
