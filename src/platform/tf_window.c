#include "platform/tf_window.h"

#include <string.h>

#define TF_MAX_POINTER_QUEUE 256u

struct tf_window {
    const tf_allocator* alloc;
    HWND hwnd;
    HINSTANCE hinst;
    uint32_t width;
    uint32_t height;
    bool should_close;
    bool resized;
    bool minimized;
    tf_wndproc_hook_fn hook_fn;
    void* hook_user_data;
    tf_pointer_sample pointer_ring[TF_MAX_POINTER_QUEUE];
    size_t pointer_count;
};

static const wchar_t k_tf_window_class[] = L"TextureForgeC17WindowClass";

static void push_pointer_sample(tf_window* win, tf_pointer_sample sample) {
    if (win->pointer_count < TF_MAX_POINTER_QUEUE) {
        win->pointer_ring[win->pointer_count++] = sample;
    }
}

static void capture_pointer(tf_window* win, UINT32 pointer_id, bool is_down) {
    POINTER_INFO info;
    memset(&info, 0, sizeof(info));
    if (!GetPointerInfo(pointer_id, &info)) {
        return;
    }

    if (info.pointerType == PT_PEN) {
        POINTER_PEN_INFO history[32];
        UINT32 count = 32u;
        if (GetPointerPenInfoHistory(pointer_id, &count, history) && count > 0u) {
            /* History entries arrive newest-first; replay chronologically. */
            for (UINT32 i = count; i > 0u; --i) {
                const POINTER_PEN_INFO* pen = &history[i - 1u];
                POINT pt = pen->pointerInfo.ptPixelLocation;
                ScreenToClient(win->hwnd, &pt);
                const bool eraser = (pen->penFlags & PEN_FLAG_ERASER) != 0u;
                const bool down_now =
                    is_down || (pen->pointerInfo.pointerFlags & POINTER_FLAG_INCONTACT) != 0u;
                const float pressure =
                    (pen->penMask & PEN_MASK_PRESSURE) ? ((float)pen->pressure / 1024.0f) : 1.0f;
                const float tx = (pen->penMask & PEN_MASK_TILT_X) ? (float)pen->tiltX : 0.0f;
                const float ty = (pen->penMask & PEN_MASK_TILT_Y) ? (float)pen->tiltY : 0.0f;

                tf_pointer_sample s = {
                    .x = (float)pt.x,
                    .y = (float)pt.y,
                    .pressure = pressure,
                    .tilt_x = tx,
                    .tilt_y = ty,
                    .is_eraser = eraser,
                    .is_down = down_now,
                };
                push_pointer_sample(win, s);
            }
            return;
        }
    }

    POINT pt = info.ptPixelLocation;
    ScreenToClient(win->hwnd, &pt);
    tf_pointer_sample s = {
        .x = (float)pt.x,
        .y = (float)pt.y,
        .pressure = 1.0f,
        .tilt_x = 0.0f,
        .tilt_y = 0.0f,
        .is_eraser = false,
        .is_down = is_down || (info.pointerFlags & POINTER_FLAG_INCONTACT) != 0u,
    };
    push_pointer_sample(win, s);
}

static LRESULT handle_window_message(tf_window* win, HWND hwnd, UINT msg, WPARAM wparam,
                                     LPARAM lparam) {
    if (win->hook_fn && win->hook_fn(hwnd, msg, wparam, lparam, win->hook_user_data)) {
        return 1;
    }

    switch (msg) {
    case WM_SIZE:
        win->minimized = (wparam == SIZE_MINIMIZED);
        if (!win->minimized) {
            win->width = (uint32_t)LOWORD(lparam);
            win->height = (uint32_t)HIWORD(lparam);
            win->resized = true;
        }
        return 0;

    case WM_POINTERDOWN:
        capture_pointer(win, GET_POINTERID_WPARAM(wparam), true);
        return 0;

    case WM_POINTERUPDATE:
        capture_pointer(win, GET_POINTERID_WPARAM(wparam), false);
        return 0;

    case WM_POINTERUP:
        capture_pointer(win, GET_POINTERID_WPARAM(wparam), false);
        return 0;

    case WM_DESTROY:
        win->should_close = true;
        PostQuitMessage(0);
        return 0;

    case WM_NCDESTROY:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        win->hwnd = NULL;
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_NCCREATE) {
        const CREATESTRUCTW* cs = (const CREATESTRUCTW*)lparam;
        tf_window* self = (tf_window*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
        if (self) {
            self->hwnd = hwnd;
        }
    }
    tf_window* self = (tf_window*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (self) {
        return handle_window_message(self, hwnd, msg, wparam, lparam);
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

TF_NODISCARD tf_result tf_window_create(const tf_allocator* alloc, const tf_window_desc* desc,
                                        tf_window** out_window) {
    if (!desc || !out_window) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_window_create invalid args");
    }
    *out_window = NULL;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    const tf_allocator* a = alloc ? alloc : tf_mem_default_allocator();
    tf_window* win = (tf_window*)TF_ALLOC(a, sizeof(tf_window));
    if (!win) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Failed to allocate tf_window");
    }
    memset(win, 0, sizeof(*win));
    win->alloc = a;
    win->hinst = GetModuleHandleW(NULL);

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = window_proc;
    wc.hInstance = win->hinst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = k_tf_window_class;
    RegisterClassExW(&wc);

    const LONG req_w = desc->width > 0u ? (LONG)desc->width : 1440;
    const LONG req_h = desc->height > 0u ? (LONG)desc->height : 900;
    RECT rc = {0, 0, req_w, req_h};
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    const wchar_t* title = desc->title ? desc->title : L"TextureForge (C17 / DirectX 12)";
    win->hwnd = CreateWindowExW(0u, k_tf_window_class, title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL,
                                win->hinst, win);
    if (!win->hwnd) {
        const DWORD err = GetLastError();
        TF_FREE(a, win);
        TF_FAIL(TF_ERR_PLATFORM, "CreateWindowExW failed (win32=%lu)", (unsigned long)err);
    }

    RECT client = {0};
    GetClientRect(win->hwnd, &client);
    win->width = (uint32_t)(client.right - client.left > 0 ? client.right - client.left : 1);
    win->height = (uint32_t)(client.bottom - client.top > 0 ? client.bottom - client.top : 1);

    ShowWindow(win->hwnd, SW_SHOWDEFAULT);
    UpdateWindow(win->hwnd);

    *out_window = win;
    return TF_OK;
}

void tf_window_destroy(tf_window* win) {
    if (!win) {
        return;
    }
    if (win->hwnd) {
        DestroyWindow(win->hwnd);
        win->hwnd = NULL;
    }
    UnregisterClassW(k_tf_window_class, win->hinst);
    const tf_allocator* a = win->alloc;
    TF_FREE(a, win);
}

void tf_window_set_wndproc_hook(tf_window* win, tf_wndproc_hook_fn fn, void* user_data) {
    if (!win) {
        return;
    }
    win->hook_fn = fn;
    win->hook_user_data = user_data;
}

bool tf_window_pump_messages(tf_window* win) {
    if (!win) {
        return false;
    }
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0u, 0u, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (msg.message == WM_QUIT) {
            win->should_close = true;
        }
    }
    return !win->should_close;
}

void tf_window_request_close(tf_window* win) {
    if (!win) {
        return;
    }
    win->should_close = true;
    if (win->hwnd) {
        PostMessageW(win->hwnd, WM_CLOSE, 0, 0);
    }
}

HWND tf_window_hwnd(const tf_window* win) { return win ? win->hwnd : NULL; }

uint32_t tf_window_width(const tf_window* win) { return win ? win->width : 0u; }

uint32_t tf_window_height(const tf_window* win) { return win ? win->height : 0u; }

bool tf_window_is_minimized(const tf_window* win) { return win ? win->minimized : false; }

bool tf_window_take_resize(tf_window* win, uint32_t* out_w, uint32_t* out_h) {
    if (!win || !win->resized || win->minimized || win->width == 0u || win->height == 0u) {
        return false;
    }
    win->resized = false;
    if (out_w) {
        *out_w = win->width;
    }
    if (out_h) {
        *out_h = win->height;
    }
    return true;
}

size_t tf_window_take_pointer_samples(tf_window* win, tf_pointer_sample* out_buf,
                                      size_t max_count) {
    if (!win || win->pointer_count == 0u) {
        return 0u;
    }
    if (!out_buf || max_count == 0u) {
        win->pointer_count = 0u;
        return 0u;
    }
    const size_t n = win->pointer_count < max_count ? win->pointer_count : max_count;
    memcpy(out_buf, win->pointer_ring, n * sizeof(tf_pointer_sample));
    win->pointer_count = 0u;
    return n;
}
