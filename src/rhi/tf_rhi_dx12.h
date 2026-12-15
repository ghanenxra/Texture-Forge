#ifndef TF_RHI_DX12_H
#define TF_RHI_DX12_H

#include "core/tf_mem.h"
#include "core/tf_result.h"
#include "rhi/c_abi.h"

#include <stdbool.h>
#include <stdint.h>

#define TF_RHI_FRAMES_IN_FLIGHT 3u

typedef struct tf_rhi_device_desc {
    bool warp;
    bool has_adapter_index;
    uint32_t adapter_index;
    const char* adapter_name;
    bool debug_layer;
    bool gpu_validation;
} tf_rhi_device_desc;

typedef struct tf_rhi_adapter_info {
    char name[128];
    uint64_t dedicated_vram_mb;
    bool is_warp;
    bool shader_model_6_6;
    bool debug_layer_active;
} tf_rhi_adapter_info;

typedef struct tf_rhi_desc_handle {
    D3D12_CPU_DESCRIPTOR_HANDLE cpu;
    D3D12_GPU_DESCRIPTOR_HANDLE gpu;
    uint32_t index;
    bool valid;
} tf_rhi_desc_handle;

typedef struct tf_rhi tf_rhi;
typedef void (*tf_rhi_record_fn)(ID3D12GraphicsCommandList* cmd, void* user_data);

TF_NODISCARD tf_result tf_rhi_create(const tf_allocator* alloc, const tf_rhi_device_desc* desc,
                                     HWND hwnd, uint32_t width, uint32_t height, tf_rhi** out_rhi);

void tf_rhi_destroy(tf_rhi* rhi);

TF_NODISCARD tf_result tf_rhi_begin_frame(tf_rhi* rhi, const float clear_rgba[4]);
TF_NODISCARD tf_result tf_rhi_end_frame_and_present(tf_rhi* rhi, bool vsync);
TF_NODISCARD tf_result tf_rhi_resize_swapchain(tf_rhi* rhi, uint32_t width, uint32_t height);

TF_NODISCARD tf_result tf_rhi_execute_immediate(tf_rhi* rhi, tf_rhi_record_fn record_fn,
                                                void* user_data);

void tf_rhi_wait_idle(tf_rhi* rhi);

TF_NODISCARD tf_result tf_rhi_alloc_srv(tf_rhi* rhi, tf_rhi_desc_handle* out_handle);
void tf_rhi_free_srv_index(tf_rhi* rhi, uint32_t index);
void tf_rhi_free_srv_cpu(tf_rhi* rhi, D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle);

ID3D12Device* tf_rhi_device(const tf_rhi* rhi);
ID3D12CommandQueue* tf_rhi_queue(const tf_rhi* rhi);
ID3D12GraphicsCommandList* tf_rhi_cmd_list(const tf_rhi* rhi);
ID3D12DescriptorHeap* tf_rhi_srv_heap(const tf_rhi* rhi);
DXGI_FORMAT tf_rhi_swapchain_format(const tf_rhi* rhi);
const tf_rhi_adapter_info* tf_rhi_get_adapter_info(const tf_rhi* rhi);
uint32_t tf_rhi_srv_descriptor_size(const tf_rhi* rhi);

#endif /* TF_RHI_DX12_H */
