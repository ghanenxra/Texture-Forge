#ifndef TF_CIMGUI_DX12_H
#define TF_CIMGUI_DX12_H

#ifndef COBJMACROS
#define COBJMACROS
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <Windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*tf_cimgui_srv_alloc_fn)(
    void* user_data,
    D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu,
    D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu);

typedef void (*tf_cimgui_srv_free_fn)(
    void* user_data,
    D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle,
    D3D12_GPU_DESCRIPTOR_HANDLE gpu_handle);

typedef struct tf_cimgui_dx12_desc {
    HWND hwnd;
    ID3D12Device* device;
    ID3D12CommandQueue* command_queue;
    int num_frames_in_flight;
    DXGI_FORMAT rtv_format;
    ID3D12DescriptorHeap* srv_heap;
    tf_cimgui_srv_alloc_fn srv_alloc_fn;
    tf_cimgui_srv_free_fn srv_free_fn;
    void* user_data;
} tf_cimgui_dx12_desc;

bool tf_cimgui_dx12_init(const tf_cimgui_dx12_desc* desc);
void tf_cimgui_dx12_shutdown(void);
void tf_cimgui_dx12_new_frame(void);
void tf_cimgui_dx12_render(ID3D12GraphicsCommandList* cmd_list);
LRESULT tf_cimgui_win32_wndproc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

#ifdef __cplusplus
}
#endif

#endif /* TF_CIMGUI_DX12_H */
