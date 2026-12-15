#pragma once

#include "core/Result.hpp"
#include "rhi/D3D12Context.hpp"

#include <Windows.h>

#include <cstdint>
#include <memory>

namespace tf::ui {

struct UiFrameStats {
    double delta_ms = 16.6;
    double fps = 60.0;
    std::uint64_t frame_count = 0;
    bool show_diagnostics = true;
};

class ImGuiLayer {
public:
    ~ImGuiLayer();
    ImGuiLayer(const ImGuiLayer&) = delete;
    ImGuiLayer& operator=(const ImGuiLayer&) = delete;

    [[nodiscard]] static core::Result<std::unique_ptr<ImGuiLayer>> create(
        HWND hwnd,
        rhi::D3D12Context& rhi);

    bool handle_win32_message(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
    void begin_frame();
    void draw_workstation(const rhi::AdapterInfo& adapter, UiFrameStats& stats);
    void end_frame_and_render(ID3D12GraphicsCommandList* cmd);

private:
    ImGuiLayer() = default;
    void apply_dark_theme();

    rhi::D3D12Context* rhi_ = nullptr;
    bool initialized_ = false;
};

} // namespace tf::ui
