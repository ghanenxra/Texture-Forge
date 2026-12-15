#ifndef TF_PLATFORM_WINDOW_H
#define TF_PLATFORM_WINDOW_H

#include "core/tf_mem.h"
#include "core/tf_result.h"
#include "core/tf_str.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <stdbool.h>
#include <stdint.h>

typedef struct tf_pointer_sample {
    float x;
    float y;
    float pressure;
    float tilt_x;
    float tilt_y;
    bool is_eraser;
    bool is_down;
} tf_pointer_sample;

TF_ARRAY_DECLARE(tf_pointer_array, tf_pointer_sample)

typedef struct tf_window_desc {
    const wchar_t* title;
    uint32_t width;
    uint32_t height;
} tf_window_desc;

typedef bool (*tf_wndproc_hook_fn)(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam,
                                   void* user_data);

typedef struct tf_window tf_window;

TF_NODISCARD tf_result tf_window_create(const tf_allocator* alloc, const tf_window_desc* desc,
                                        tf_window** out_window);

void tf_window_destroy(tf_window* win);
void tf_window_set_wndproc_hook(tf_window* win, tf_wndproc_hook_fn fn, void* user_data);
bool tf_window_pump_messages(tf_window* win);
void tf_window_request_close(tf_window* win);

HWND tf_window_hwnd(const tf_window* win);
uint32_t tf_window_width(const tf_window* win);
uint32_t tf_window_height(const tf_window* win);
bool tf_window_is_minimized(const tf_window* win);
bool tf_window_take_resize(tf_window* win, uint32_t* out_w, uint32_t* out_h);
size_t tf_window_take_pointer_samples(tf_window* win, tf_pointer_sample* out_buf, size_t max_count);

#endif /* TF_PLATFORM_WINDOW_H */
