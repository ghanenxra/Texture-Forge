#include "ui/tf_ui.h"

#include "core/tf_log.h"
#include "core/tf_math.h"
#include "tf_cimgui_dx12.h"

#ifndef CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#endif
#include "cimgui.h"

#include <string.h>

struct tf_ui {
    const tf_allocator* alloc;
    tf_rhi* rhi;
    bool initialized;
};

static void ui_srv_alloc_cb(void* user_data, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu,
                            D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
    tf_rhi* rhi = (tf_rhi*)user_data;
    tf_rhi_desc_handle h = {0};
    if (tf_rhi_alloc_srv(rhi, &h) != TF_OK) {
        tf_log_error("cimgui SRV descriptor allocation failed");
        memset(out_cpu, 0, sizeof(*out_cpu));
        memset(out_gpu, 0, sizeof(*out_gpu));
        return;
    }
    *out_cpu = h.cpu;
    *out_gpu = h.gpu;
}

static void ui_srv_free_cb(void* user_data, D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle,
                           D3D12_GPU_DESCRIPTOR_HANDLE gpu_handle) {
    (void)gpu_handle;
    tf_rhi_free_srv_cpu((tf_rhi*)user_data, cpu_handle);
}

static void apply_dark_workstation_theme(void) {
    igStyleColorsDark(NULL);
    ImGuiStyle* style = igGetStyle();
    if (!style) {
        return;
    }
    style->WindowRounding = 4.0f;
    style->FrameRounding = 3.0f;
    style->TabRounding = 3.0f;
    style->ScrollbarRounding = 4.0f;
    style->WindowBorderSize = 1.0f;
    style->FrameBorderSize = 1.0f;

    style->Colors[ImGuiCol_WindowBg] = (ImVec4_c){0.082f, 0.094f, 0.114f, 1.0f};
    style->Colors[ImGuiCol_ChildBg] = (ImVec4_c){0.067f, 0.078f, 0.098f, 1.0f};
    style->Colors[ImGuiCol_MenuBarBg] = style->Colors[ImGuiCol_WindowBg];
    style->Colors[ImGuiCol_Header] = (ImVec4_c){0.165f, 0.212f, 0.278f, 1.0f};
    style->Colors[ImGuiCol_HeaderHovered] = (ImVec4_c){0.220f, 0.310f, 0.420f, 1.0f};
    style->Colors[ImGuiCol_Button] = (ImVec4_c){0.145f, 0.176f, 0.224f, 1.0f};
    style->Colors[ImGuiCol_ButtonHovered] = (ImVec4_c){0.220f, 0.365f, 0.565f, 1.0f};
    style->Colors[ImGuiCol_Tab] = (ImVec4_c){0.102f, 0.122f, 0.153f, 1.0f};
    style->Colors[ImGuiCol_TabSelected] = (ImVec4_c){0.176f, 0.310f, 0.486f, 1.0f};
    style->Colors[ImGuiCol_TitleBgActive] = (ImVec4_c){0.090f, 0.110f, 0.137f, 1.0f};
}

TF_NODISCARD tf_result tf_ui_create(const tf_allocator* alloc, HWND hwnd, tf_rhi* rhi,
                                    tf_ui** out_ui) {
    if (!hwnd || !rhi || !out_ui) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_ui_create requires valid hwnd and rhi");
    }
    *out_ui = NULL;

    const tf_allocator* a = alloc ? alloc : tf_mem_default_allocator();
    tf_ui* ui = (tf_ui*)TF_ALLOC(a, sizeof(tf_ui));
    if (!ui) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Failed allocating tf_ui");
    }
    memset(ui, 0, sizeof(*ui));
    ui->alloc = a;
    ui->rhi = rhi;

    const tf_cimgui_dx12_desc init_desc = {
        .hwnd = hwnd,
        .device = tf_rhi_device(rhi),
        .command_queue = tf_rhi_queue(rhi),
        .num_frames_in_flight = (int)TF_RHI_FRAMES_IN_FLIGHT,
        .rtv_format = tf_rhi_swapchain_format(rhi),
        .srv_heap = tf_rhi_srv_heap(rhi),
        .srv_alloc_fn = ui_srv_alloc_cb,
        .srv_free_fn = ui_srv_free_cb,
        .user_data = rhi,
    };

    if (!tf_cimgui_dx12_init(&init_desc)) {
        TF_FREE(a, ui);
        TF_FAIL(TF_ERR_D3D12, "tf_cimgui_dx12_init failed");
    }

    apply_dark_workstation_theme();
    ui->initialized = true;
    *out_ui = ui;
    return TF_OK;
}

void tf_ui_destroy(tf_ui* ui) {
    if (!ui) {
        return;
    }
    if (ui->initialized) {
        if (ui->rhi) {
            tf_rhi_wait_idle(ui->rhi);
        }
        tf_cimgui_dx12_shutdown();
        ui->initialized = false;
    }
    const tf_allocator* a = ui->alloc;
    TF_FREE(a, ui);
}

void tf_ui_begin_frame(tf_ui* ui) {
    if (!ui || !ui->initialized) {
        return;
    }
    tf_cimgui_dx12_new_frame();
}

void tf_ui_draw_workstation(tf_ui* ui, const tf_rhi_adapter_info* adapter,
                            const tf_ui_frame_stats* stats, uint32_t simd_isa,
                            size_t embedded_shader_count) {
    if (!ui || !ui->initialized || !adapter || !stats) {
        return;
    }

    igDockSpaceOverViewport(0u, igGetMainViewport(), 0, NULL);

    if (igBegin("Viewport 2D / 3D (M0 DirectX 12 C17 Host)", NULL, 0)) {
        igText("TextureForge v0.1.0-dev | Pure C17 + DirectX 12 + HLSL SM 6.6 + cimgui");
        igSeparator();
        igText("GPU Adapter   : %s (%llu MB VRAM)", adapter->name,
               (unsigned long long)adapter->dedicated_vram_mb);
        igText("Execution Mode: %s", adapter->is_warp ? "D3D12 WARP Software" : "Hardware FL12_0+");
        igText("Shader Model  : %s",
               adapter->shader_model_6_6 ? "SM 6.6 Supported" : "Below SM 6.6");
        igText("Debug Layer   : %s", adapter->debug_layer_active ? "Active" : "Inactive");
        igText("SIMD Path     : %s",
               (simd_isa == (uint32_t)TF_SIMD_AVX2) ? "AVX2 (CPUID)" : "SSE4.1");
        igText("Embedded CSOs : %zu (via tools/bin2c.c)", embedded_shader_count);
        igText("Frame Stats   : %.1f FPS (%.2f ms) | Frame #%llu", stats->fps, stats->delta_ms,
               (unsigned long long)stats->frame_count);
        igSeparator();
        igText("M0 Status: Window + cimgui DX12 clear-screen + bin2c + C/HLSL ABI green.");
    }
    igEnd();

    if (igBegin("Pipeline Parameters", NULL, 0)) {
        igText("PBR graph controls arrive in M2-M4:");
        igText(" - Albedo HSV / Levels, Height, Gaussian Blur, Sharpen (M2)");
        igText(" - Sobel Normal (+Y/-Y), Horizon AO, Channel Packer, Blend (M3)");
        igText(" - Seamless Procedural Generators (M4)");
    }
    igEnd();

    if (igBegin("Perf & Allocator Overlay", NULL, 0)) {
        igText("Live Heap Allocs : %zu (%zu bytes)", tf_mem_live_allocation_count(),
               tf_mem_live_bytes());
        igText("Timestamp Queries: Scheduled for M1");
    }
    igEnd();
}

void tf_ui_end_frame_and_render(tf_ui* ui, ID3D12GraphicsCommandList* cmd) {
    if (!ui || !ui->initialized || !cmd) {
        return;
    }
    tf_cimgui_dx12_render(cmd);
}

bool tf_ui_handle_win32_message(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    return tf_cimgui_win32_wndproc(hwnd, msg, wparam, lparam) != 0;
}
