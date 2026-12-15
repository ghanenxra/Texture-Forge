#include "tf_cimgui_dx12.h"

#include "imgui.h"
#include "imgui_impl_dx12.h"
#include "imgui_impl_win32.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd,
    UINT msg,
    WPARAM wParam,
    LPARAM lParam);

namespace {

struct SrvBridgeState {
    tf_cimgui_srv_alloc_fn alloc_fn = nullptr;
    tf_cimgui_srv_free_fn free_fn = nullptr;
    void* user_data = nullptr;
    bool initialized = false;
};

SrvBridgeState g_bridge{};

void srv_alloc_trampoline(
    ImGui_ImplDX12_InitInfo*,
    D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu,
    D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
    if (g_bridge.alloc_fn) {
        g_bridge.alloc_fn(g_bridge.user_data, out_cpu, out_gpu);
    }
}

void srv_free_trampoline(
    ImGui_ImplDX12_InitInfo*,
    D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle,
    D3D12_GPU_DESCRIPTOR_HANDLE gpu_handle) {
    if (g_bridge.free_fn) {
        g_bridge.free_fn(g_bridge.user_data, cpu_handle, gpu_handle);
    }
}

} // namespace

extern "C" {

bool tf_cimgui_dx12_init(const tf_cimgui_dx12_desc* desc) {
    if (!desc || !desc->hwnd || !desc->device || !desc->command_queue || !desc->srv_heap ||
        !desc->srv_alloc_fn || !desc->srv_free_fn) {
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    const float dpi_scale = ImGui_ImplWin32_GetDpiScaleForHwnd(desc->hwnd);
    if (dpi_scale > 0.0f) {
        ImGuiStyle& style = ImGui::GetStyle();
        style.ScaleAllSizes(dpi_scale);
        style.FontScaleDpi = dpi_scale;
    }

    if (!ImGui_ImplWin32_Init(desc->hwnd)) {
        ImGui::DestroyContext();
        return false;
    }

    g_bridge.alloc_fn = desc->srv_alloc_fn;
    g_bridge.free_fn = desc->srv_free_fn;
    g_bridge.user_data = desc->user_data;

    ImGui_ImplDX12_InitInfo init_info{};
    init_info.Device = desc->device;
    init_info.CommandQueue = desc->command_queue;
    init_info.NumFramesInFlight = desc->num_frames_in_flight;
    init_info.RTVFormat = desc->rtv_format;
    init_info.DSVFormat = DXGI_FORMAT_UNKNOWN;
    init_info.UserData = &g_bridge;
    init_info.SrvDescriptorHeap = desc->srv_heap;
    init_info.SrvDescriptorAllocFn = &srv_alloc_trampoline;
    init_info.SrvDescriptorFreeFn = &srv_free_trampoline;

    if (!ImGui_ImplDX12_Init(&init_info)) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_bridge = {};
        return false;
    }

    g_bridge.initialized = true;
    return true;
}

void tf_cimgui_dx12_shutdown(void) {
    if (!g_bridge.initialized) {
        return;
    }
    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    g_bridge = {};
}

void tf_cimgui_dx12_new_frame(void) {
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void tf_cimgui_dx12_render(ID3D12GraphicsCommandList* cmd_list) {
    ImGui::Render();
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), cmd_list);
}

LRESULT tf_cimgui_win32_wndproc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    return ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam);
}

} // extern "C"
