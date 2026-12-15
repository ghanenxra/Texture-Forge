#ifndef TF_RHI_C_ABI_H
#define TF_RHI_C_ABI_H

/*
 * Canonical C17 wrappers around Direct3D 12 COM methods that return structs by value.
 * Calling these through raw vtables with the hidden RetVal parameter prevents x64 ABI
 * stack/register corruption quirks in C mode. Never invoke raw GetDesc /
 * GetCPUDescriptorHandleForHeapStart / GetGPUDescriptorHandleForHeapStart outside this file.
 */

#ifndef COBJMACROS
#define COBJMACROS
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <Windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3d12shader.h>

#define TF_RELEASE(ptr)                                                                            \
    do {                                                                                           \
        if ((ptr) != NULL) {                                                                       \
            (ptr)->lpVtbl->Release(ptr);                                                           \
            (ptr) = NULL;                                                                          \
        }                                                                                          \
    } while (0)

static inline D3D12_DESCRIPTOR_HEAP_DESC tf_d3d12_heap_get_desc(ID3D12DescriptorHeap* heap) {
    D3D12_DESCRIPTOR_HEAP_DESC out = {0};
    if (heap) {
        (void)ID3D12DescriptorHeap_GetDesc(heap, &out);
    }
    return out;
}

static inline D3D12_CPU_DESCRIPTOR_HANDLE tf_d3d12_heap_cpu_start(ID3D12DescriptorHeap* heap) {
    D3D12_CPU_DESCRIPTOR_HANDLE out = {0};
    if (heap) {
        (void)ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(heap, &out);
    }
    return out;
}

static inline D3D12_GPU_DESCRIPTOR_HANDLE tf_d3d12_heap_gpu_start(ID3D12DescriptorHeap* heap) {
    D3D12_GPU_DESCRIPTOR_HANDLE out = {0};
    if (heap) {
        (void)ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(heap, &out);
    }
    return out;
}

static inline D3D12_RESOURCE_DESC tf_d3d12_resource_get_desc(ID3D12Resource* res) {
    D3D12_RESOURCE_DESC out = {0};
    if (res) {
        (void)ID3D12Resource_GetDesc(res, &out);
    }
    return out;
}

static inline D3D12_COMMAND_QUEUE_DESC tf_d3d12_queue_get_desc(ID3D12CommandQueue* queue) {
    D3D12_COMMAND_QUEUE_DESC out = {0};
    if (queue) {
        (void)ID3D12CommandQueue_GetDesc(queue, &out);
    }
    return out;
}

static inline D3D12_HEAP_DESC tf_d3d12_memheap_get_desc(ID3D12Heap* heap) {
    D3D12_HEAP_DESC out = {0};
    if (heap) {
        (void)ID3D12Heap_GetDesc(heap, &out);
    }
    return out;
}

static inline LUID tf_d3d12_device_get_luid(ID3D12Device* dev) {
    LUID out = {0};
    if (dev) {
        (void)ID3D12Device_GetAdapterLuid(dev, &out);
    }
    return out;
}

#endif /* TF_RHI_C_ABI_H */
