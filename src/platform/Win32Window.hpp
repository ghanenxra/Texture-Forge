#pragma once

#include "core/Result.hpp"

#include <Windows.h>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace tf::platform {

struct PointerSample {
    float x = 0.0f;
    float y = 0.0f;
    float pressure = 1.0f;
    float tilt_x = 0.0f;
    float tilt_y = 0.0f;
    bool is_eraser = false;
    bool is_down = false;
};

struct WindowDesc {
    std::wstring title = L"TextureForge (DirectX 12)";
    std::uint32_t width = 1440;
    std::uint32_t height = 900;
};

class Win32Window {
public:
    using WndProcHookFn = bool (*)(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, void* user_data);

    ~Win32Window();
    Win32Window(const Win32Window&) = delete;
    Win32Window& operator=(const Win32Window&) = delete;
    Win32Window(Win32Window&&) noexcept;
    Win32Window& operator=(Win32Window&&) noexcept;

    [[nodiscard]] static core::Result<Win32Window> create(const WindowDesc& desc);

    bool pump_messages();
    void set_wndproc_hook(WndProcHookFn hook_fn, void* user_data) noexcept {
        hook_fn_ = hook_fn;
        hook_user_data_ = user_data;
    }
    void request_close();

    [[nodiscard]] HWND hwnd() const noexcept { return hwnd_; }
    [[nodiscard]] std::uint32_t width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t height() const noexcept { return height_; }
    [[nodiscard]] bool should_close() const noexcept { return should_close_; }
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::uint32_t>> take_resize();
    [[nodiscard]] std::vector<PointerSample> take_pointer_samples();

private:
    Win32Window() = default;
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
    LRESULT handle_message(UINT msg, WPARAM wparam, LPARAM lparam);
    void capture_pointer(UINT32 pointer_id, bool is_down);

    HWND hwnd_ = nullptr;
    HINSTANCE hinst_ = nullptr;
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
    bool should_close_ = false;
    bool resized_ = false;
    bool minimized_ = false;
    WndProcHookFn hook_fn_ = nullptr;
    void* hook_user_data_ = nullptr;
    std::vector<PointerSample> pointer_queue_{};
};

} // namespace tf::platform
