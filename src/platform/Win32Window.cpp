#include "platform/Win32Window.hpp"

#include <algorithm>
#include <format>

namespace tf::platform {

namespace {
constexpr wchar_t kWindowClassName[] = L"TextureForgeWindowClass";
}

Win32Window::~Win32Window() {
    if (hwnd_) {
        ::DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

Win32Window::Win32Window(Win32Window&& other) noexcept
    : hwnd_(other.hwnd_),
      hinst_(other.hinst_),
      width_(other.width_),
      height_(other.height_),
      should_close_(other.should_close_),
      resized_(other.resized_),
      minimized_(other.minimized_),
      hook_fn_(other.hook_fn_),
      hook_user_data_(other.hook_user_data_),
      pointer_queue_(std::move(other.pointer_queue_)) {
    other.hwnd_ = nullptr;
    other.hook_fn_ = nullptr;
    other.hook_user_data_ = nullptr;
    if (hwnd_) {
        ::SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    }
}

Win32Window& Win32Window::operator=(Win32Window&& other) noexcept {
    if (this != &other) {
        if (hwnd_) {
            ::DestroyWindow(hwnd_);
        }
        hwnd_ = other.hwnd_;
        hinst_ = other.hinst_;
        width_ = other.width_;
        height_ = other.height_;
        should_close_ = other.should_close_;
        resized_ = other.resized_;
        minimized_ = other.minimized_;
        hook_fn_ = other.hook_fn_;
        hook_user_data_ = other.hook_user_data_;
        pointer_queue_ = std::move(other.pointer_queue_);
        other.hwnd_ = nullptr;
        other.hook_fn_ = nullptr;
        other.hook_user_data_ = nullptr;
        if (hwnd_) {
            ::SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        }
    }
    return *this;
}

core::Result<Win32Window> Win32Window::create(const WindowDesc& desc) {
    ::SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    Win32Window win;
    win.hinst_ = ::GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = &Win32Window::wnd_proc;
    wc.hInstance = win.hinst_;
    wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClassName;
    ::RegisterClassExW(&wc);

    RECT rc{0, 0, static_cast<LONG>(desc.width), static_cast<LONG>(desc.height)};
    ::AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    win.hwnd_ = ::CreateWindowExW(
        0,
        kWindowClassName,
        desc.title.c_str(),
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rc.right - rc.left,
        rc.bottom - rc.top,
        nullptr,
        nullptr,
        win.hinst_,
        &win);

    if (!win.hwnd_) {
        return core::make_error(
            std::format("CreateWindowExW failed with Win32 error {}", ::GetLastError()),
            static_cast<long>(::GetLastError()));
    }

    RECT client{};
    ::GetClientRect(win.hwnd_, &client);
    win.width_ = static_cast<std::uint32_t>(std::max<LONG>(1, client.right - client.left));
    win.height_ = static_cast<std::uint32_t>(std::max<LONG>(1, client.bottom - client.top));

    ::ShowWindow(win.hwnd_, SW_SHOWDEFAULT);
    ::UpdateWindow(win.hwnd_);
    return win;
}

bool Win32Window::pump_messages() {
    MSG msg{};
    while (::PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
        if (msg.message == WM_QUIT) {
            should_close_ = true;
        }
    }
    return !should_close_;
}

void Win32Window::request_close() {
    should_close_ = true;
    if (hwnd_) {
        ::PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    }
}

std::optional<std::pair<std::uint32_t, std::uint32_t>> Win32Window::take_resize() {
    if (!resized_ || minimized_ || width_ == 0 || height_ == 0) {
        return std::nullopt;
    }
    resized_ = false;
    return std::pair{width_, height_};
}

std::vector<PointerSample> Win32Window::take_pointer_samples() {
    std::vector<PointerSample> out;
    out.swap(pointer_queue_);
    return out;
}

LRESULT CALLBACK Win32Window::wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        auto* self = static_cast<Win32Window*>(cs->lpCreateParams);
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self) {
            self->hwnd_ = hwnd;
        }
    }
    auto* self = reinterpret_cast<Win32Window*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) {
        return self->handle_message(msg, wparam, lparam);
    }
    return ::DefWindowProcW(hwnd, msg, wparam, lparam);
}

LRESULT Win32Window::handle_message(UINT msg, WPARAM wparam, LPARAM lparam) {
    if (hook_fn_ && hook_fn_(hwnd_, msg, wparam, lparam, hook_user_data_)) {
        return 1;
    }

    switch (msg) {
    case WM_SIZE:
        minimized_ = (wparam == SIZE_MINIMIZED);
        if (!minimized_) {
            width_ = static_cast<std::uint32_t>(LOWORD(lparam));
            height_ = static_cast<std::uint32_t>(HIWORD(lparam));
            resized_ = true;
        }
        return 0;

    case WM_POINTERDOWN:
        capture_pointer(GET_POINTERID_WPARAM(wparam), true);
        break;
    case WM_POINTERUPDATE:
        capture_pointer(GET_POINTERID_WPARAM(wparam), (wparam & POINTER_MESSAGE_FLAG_INCONTACT) != 0);
        break;
    case WM_POINTERUP:
        capture_pointer(GET_POINTERID_WPARAM(wparam), false);
        break;

    case WM_DESTROY:
        should_close_ = true;
        ::PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return ::DefWindowProcW(hwnd_, msg, wparam, lparam);
}

void Win32Window::capture_pointer(UINT32 pointer_id, bool is_down) {
    POINTER_INPUT_TYPE ptype = PT_POINTER;
    if (!::GetPointerType(pointer_id, &ptype) || ptype != PT_PEN) {
        return;
    }
    POINTER_PEN_INFO pen_info{};
    if (!::GetPointerPenInfo(pointer_id, &pen_info)) {
        return;
    }
    POINT pt = pen_info.pointerInfo.ptPixelLocation;
    ::ScreenToClient(hwnd_, &pt);

    PointerSample sample{};
    sample.x = static_cast<float>(pt.x);
    sample.y = static_cast<float>(pt.y);
    sample.pressure = (pen_info.penMask & PEN_MASK_PRESSURE)
        ? static_cast<float>(pen_info.pressure) / 1024.0f
        : (is_down ? 1.0f : 0.0f);
    sample.tilt_x = (pen_info.penMask & PEN_MASK_TILT_X) ? static_cast<float>(pen_info.tiltX) : 0.0f;
    sample.tilt_y = (pen_info.penMask & PEN_MASK_TILT_Y) ? static_cast<float>(pen_info.tiltY) : 0.0f;
    sample.is_eraser = (pen_info.penFlags & PEN_FLAG_ERASER) != 0;
    sample.is_down = is_down;
    pointer_queue_.push_back(sample);
}

} // namespace tf::platform
