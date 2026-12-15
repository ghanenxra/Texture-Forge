#include "app/Application.hpp"

#include "core/Log.hpp"
#include "platform/HighResTimer.hpp"
#include "platform/Win32Window.hpp"
#include "rhi/D3D12Context.hpp"
#include "ui/ImGuiLayer.hpp"

#include <algorithm>
#include <charconv>

namespace tf::app {

LaunchOptions parse_launch_options(const std::vector<std::string>& args) {
    LaunchOptions opts{};
#ifndef NDEBUG
    opts.debug_layer = true;
#endif
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--warp") {
            opts.warp = true;
        } else if (arg == "--debug-layer") {
            opts.debug_layer = true;
        } else if (arg == "--gpu-validation") {
            opts.debug_layer = true;
            opts.gpu_validation = true;
        } else if (arg == "--adapter" && i + 1 < args.size()) {
            const std::string& val = args[++i];
            std::uint32_t idx = 0;
            auto [ptr, ec] = std::from_chars(val.data(), val.data() + val.size(), idx);
            if (ec == std::errc() && ptr == val.data() + val.size()) {
                opts.adapter_index = idx;
            } else {
                opts.adapter_name = val;
            }
        } else if (arg == "--smoke-frames" && i + 1 < args.size()) {
            const std::string& val = args[++i];
            std::uint64_t frames = 0;
            auto [ptr, ec] = std::from_chars(val.data(), val.data() + val.size(), frames);
            if (ec == std::errc()) {
                opts.smoke_frames = frames;
            }
        }
    }
    return opts;
}

core::Result<int> Application::run(const LaunchOptions& opts) {
    core::init_logging();

    platform::WindowDesc win_desc{};
    win_desc.title = opts.warp ? L"TextureForge (DirectX 12 - WARP)" : L"TextureForge (DirectX 12)";
    auto win_res = platform::Win32Window::create(win_desc);
    if (!win_res) {
        return win_res.error();
    }
    auto window = std::move(win_res.value());

    rhi::DeviceDesc dev_desc{};
    dev_desc.warp = opts.warp;
    dev_desc.adapter_index = opts.adapter_index;
    dev_desc.adapter_name = opts.adapter_name;
    dev_desc.debug_layer = opts.debug_layer;
    dev_desc.gpu_validation = opts.gpu_validation;

    auto rhi_res = rhi::D3D12Context::create(dev_desc, window.hwnd(), window.width(), window.height());
    if (!rhi_res) {
        return rhi_res.error();
    }
    auto rhi = std::move(rhi_res.value());

    auto ui_res = ui::ImGuiLayer::create(window.hwnd(), *rhi);
    if (!ui_res) {
        return ui_res.error();
    }
    auto ui = std::move(ui_res.value());

    window.set_wndproc_hook(
        +[](HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, void* user_data) -> bool {
            if (msg == WM_KEYDOWN && wparam == VK_F1) {
                return false;
            }
            auto* layer = static_cast<ui::ImGuiLayer*>(user_data);
            return layer && layer->handle_win32_message(hwnd, msg, wparam, lparam);
        },
        ui.get());

    platform::HighResTimer timer;
    ui::UiFrameStats stats{};
    constexpr float kClearColor[4] = {0.067f, 0.078f, 0.098f, 1.0f};

    while (window.pump_messages()) {
        if (auto resize = window.take_resize()) {
            auto r_res = rhi->resize_swapchain(resize->first, resize->second);
            if (!r_res) {
                return r_res.error();
            }
        }

        // Drain coalesced pointer samples (pen pressure/tilt wired in M8)
        (void)window.take_pointer_samples();

        const double dt = std::max(0.0001, timer.tick());
        stats.delta_ms = dt * 1000.0;
        stats.fps = 1.0 / dt;
        ++stats.frame_count;

        auto bf = rhi->begin_frame(kClearColor);
        if (!bf) {
            return bf.error();
        }

        ui->begin_frame();
        ui->draw_workstation(rhi->adapter_info(), stats);
        ui->end_frame_and_render(rhi->cmd_list());

        auto ef = rhi->end_frame_and_present(true);
        if (!ef) {
            return ef.error();
        }

        if (opts.smoke_frames > 0 && stats.frame_count >= opts.smoke_frames) {
            window.request_close();
            break;
        }
    }

    rhi->wait_idle();
    ui.reset();
    rhi.reset();
    return 0;
}

} // namespace tf::app
