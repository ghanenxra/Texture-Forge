#include "ui/ImGuiLayer.hpp"

#include "core/Log.hpp"

#include <imgui.h>
#include <imgui_impl_dx12.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace tf::ui {

namespace {

void srv_alloc_cb(
    ImGui_ImplDX12_InitInfo* info,
    D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu,
    D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
    auto* rhi = static_cast<rhi::D3D12Context*>(info->UserData);
    auto res = rhi->srv_heap().allocate();
    if (!res) {
        core::log_error("ImGui SRV descriptor allocation failed: " + res.error().message);
        *out_cpu = {};
        *out_gpu = {};
        return;
    }
    *out_cpu = res.value().cpu;
    *out_gpu = res.value().gpu;
}

void srv_free_cb(
    ImGui_ImplDX12_InitInfo* info,
    D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle,
    D3D12_GPU_DESCRIPTOR_HANDLE) {
    auto* rhi = static_cast<rhi::D3D12Context*>(info->UserData);
    const SIZE_T start = rhi->srv_heap().native()->GetCPUDescriptorHandleForHeapStart().ptr;
    const std::uint32_t inc = rhi->srv_heap().descriptor_size();
    if (cpu_handle.ptr >= start && inc > 0) {
        const auto idx = static_cast<std::uint32_t>((cpu_handle.ptr - start) / inc);
        rhi->srv_heap().free(idx);
    }
}

} // namespace

ImGuiLayer::~ImGuiLayer() {
    if (initialized_) {
        if (rhi_) {
            rhi_->wait_idle();
        }
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        initialized_ = false;
    }
}

core::Result<std::unique_ptr<ImGuiLayer>> ImGuiLayer::create(HWND hwnd, rhi::D3D12Context& rhi) {
    if (!hwnd) {
        return core::make_error("ImGuiLayer::create requires a valid HWND");
    }

    auto layer = std::unique_ptr<ImGuiLayer>(new ImGuiLayer());
    layer->rhi_ = &rhi;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    const float dpi_scale = ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd);
    if (dpi_scale > 0.0f) {
        io.FontGlobalScale = dpi_scale;
    }

    layer->apply_dark_theme();

    if (!ImGui_ImplWin32_Init(hwnd)) {
        ImGui::DestroyContext();
        return core::make_error("ImGui_ImplWin32_Init failed");
    }

    ImGui_ImplDX12_InitInfo init_info{};
    init_info.Device = rhi.device();
    init_info.CommandQueue = rhi.queue();
    init_info.NumFramesInFlight = static_cast<int>(rhi::kFramesInFlight);
    init_info.RTVFormat = rhi.swapchain_format();
    init_info.DSVFormat = DXGI_FORMAT_UNKNOWN;
    init_info.UserData = &rhi;
    init_info.SrvDescriptorHeap = rhi.srv_heap().native();
    init_info.SrvDescriptorAllocFn = &srv_alloc_cb;
    init_info.SrvDescriptorFreeFn = &srv_free_cb;

    if (!ImGui_ImplDX12_Init(&init_info)) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return core::make_error("ImGui_ImplDX12_Init failed");
    }

    layer->initialized_ = true;
    return layer;
}

void ImGuiLayer::apply_dark_theme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 4.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.WindowPadding = ImVec2(10.0f, 10.0f);

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.082f, 0.098f, 0.125f, 1.0f);
    c[ImGuiCol_ChildBg] = ImVec4(0.098f, 0.114f, 0.145f, 1.0f);
    c[ImGuiCol_TitleBg] = ImVec4(0.067f, 0.078f, 0.102f, 1.0f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.090f, 0.110f, 0.145f, 1.0f);
    c[ImGuiCol_Border] = ImVec4(0.165f, 0.200f, 0.255f, 1.0f);
    c[ImGuiCol_FrameBg] = ImVec4(0.067f, 0.082f, 0.106f, 1.0f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.125f, 0.155f, 0.200f, 1.0f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.155f, 0.200f, 0.270f, 1.0f);
    c[ImGuiCol_Tab] = ImVec4(0.102f, 0.122f, 0.157f, 1.0f);
    c[ImGuiCol_TabHovered] = ImVec4(0.055f, 0.560f, 0.850f, 0.65f);
    c[ImGuiCol_TabSelected] = ImVec4(0.055f, 0.647f, 0.914f, 0.85f);
    c[ImGuiCol_Button] = ImVec4(0.133f, 0.157f, 0.204f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.180f, 0.220f, 0.285f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.055f, 0.647f, 0.914f, 1.0f);
    c[ImGuiCol_CheckMark] = ImVec4(0.220f, 0.741f, 0.973f, 1.0f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.220f, 0.741f, 0.973f, 1.0f);
    c[ImGuiCol_SliderGrabActive] = ImVec4(0.490f, 0.827f, 0.988f, 1.0f);
}

bool ImGuiLayer::handle_win32_message(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    return ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam) != 0;
}

void ImGuiLayer::begin_frame() {
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::draw_workstation(const rhi::AdapterInfo& adapter, UiFrameStats& stats) {
    if (ImGui::IsKeyPressed(ImGuiKey_F1)) {
        stats.show_diagnostics = !stats.show_diagnostics;
    }

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowViewport(vp->ID);

    constexpr ImGuiWindowFlags kHostFlags =
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_MenuBar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("TextureForgeDockHost", nullptr, kHostFlags);
    ImGui::PopStyleVar();

    if (ImGui::BeginMenuBar()) {
        ImGui::TextUnformatted("TEXTUREFORGE  v0.1.0-m0");
        ImGui::Separator();
        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Diagnostics Overlay (F1)", nullptr, &stats.show_diagnostics);
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    const ImGuiID dockspace_id = ImGui::GetID("TextureForgeMainDockspace");
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::End();

    if (stats.show_diagnostics) {
        ImGui::SetNextWindowSize(ImVec2(430.0f, 220.0f), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("M0 DX12 Status & Diagnostics", &stats.show_diagnostics)) {
            ImGui::Text("Adapter : %s", adapter.name.c_str());
            ImGui::Text("VRAM    : %llu MB", static_cast<unsigned long long>(adapter.dedicated_vram_mb));
            ImGui::Text("Backend : %s", adapter.is_warp ? "D3D12 WARP (Software)" : "D3D12 Hardware");
            ImGui::Text("SM 6.6  : %s", adapter.shader_model_6_6 ? "Supported" : "Unavailable");
            ImGui::Text("Debug   : %s", adapter.debug_layer_active ? "Active" : "Inactive");
            ImGui::Separator();
            ImGui::Text("Frame   : %llu  (%.2f ms / %.1f FPS)",
                static_cast<unsigned long long>(stats.frame_count),
                stats.delta_ms,
                stats.fps);
            ImGui::TextDisabled("M0 Clear-Screen Active. M1 RHI & M2 PBR passes coming next.");
        }
        ImGui::End();
    }
}

void ImGuiLayer::end_frame_and_render(ID3D12GraphicsCommandList* cmd) {
    ImGui::Render();
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), cmd);
}

} // namespace tf::ui
