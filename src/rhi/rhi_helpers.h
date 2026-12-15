#ifndef TF_RHI_HELPERS_H
#define TF_RHI_HELPERS_H

#include "core/tf_result.h"
#include "rhi/c_abi.h"

#include <stdint.h>

static inline D3D12_HEAP_PROPERTIES tf_d3d12_heap_props(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES p = {
        .Type = type,
        .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
        .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
        .CreationNodeMask = 1u,
        .VisibleNodeMask = 1u,
    };
    return p;
}

static inline D3D12_RESOURCE_DESC tf_d3d12_buf_desc(UINT64 size_bytes, D3D12_RESOURCE_FLAGS flags) {
    D3D12_RESOURCE_DESC d = {
        .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
        .Alignment = 0u,
        .Width = size_bytes,
        .Height = 1u,
        .DepthOrArraySize = 1u,
        .MipLevels = 1u,
        .Format = DXGI_FORMAT_UNKNOWN,
        .SampleDesc = {.Count = 1u, .Quality = 0u},
        .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
        .Flags = flags,
    };
    return d;
}

static inline D3D12_RESOURCE_DESC tf_d3d12_tex2d_desc(DXGI_FORMAT format, UINT64 width, UINT height,
                                                      D3D12_RESOURCE_FLAGS flags) {
    D3D12_RESOURCE_DESC d = {
        .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
        .Alignment = 0u,
        .Width = width,
        .Height = height,
        .DepthOrArraySize = 1u,
        .MipLevels = 1u,
        .Format = format,
        .SampleDesc = {.Count = 1u, .Quality = 0u},
        .Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN,
        .Flags = flags,
    };
    return d;
}

static inline D3D12_RESOURCE_BARRIER tf_d3d12_barrier_transition(ID3D12Resource* res,
                                                                 D3D12_RESOURCE_STATES before,
                                                                 D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER b = {0};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    b.Transition.pResource = res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = before;
    b.Transition.StateAfter = after;
    return b;
}

static inline D3D12_RESOURCE_BARRIER tf_d3d12_barrier_uav(ID3D12Resource* res) {
    D3D12_RESOURCE_BARRIER b = {0};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    b.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    b.UAV.pResource = res;
    return b;
}

static inline D3D12_RESOURCE_BARRIER tf_d3d12_barrier_aliasing(ID3D12Resource* before,
                                                               ID3D12Resource* after) {
    D3D12_RESOURCE_BARRIER b = {0};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_ALIASING;
    b.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    b.Aliasing.pResourceBefore = before;
    b.Aliasing.pResourceAfter = after;
    return b;
}

static inline D3D12_CPU_DESCRIPTOR_HANDLE tf_d3d12_cpu_offset(D3D12_CPU_DESCRIPTOR_HANDLE base,
                                                              UINT index, UINT stride) {
    D3D12_CPU_DESCRIPTOR_HANDLE out = {base.ptr + (SIZE_T)index * (SIZE_T)stride};
    return out;
}

static inline D3D12_GPU_DESCRIPTOR_HANDLE tf_d3d12_gpu_offset(D3D12_GPU_DESCRIPTOR_HANDLE base,
                                                              UINT index, UINT stride) {
    D3D12_GPU_DESCRIPTOR_HANDLE out = {base.ptr + (UINT64)index * (UINT64)stride};
    return out;
}

static inline D3D12_DESCRIPTOR_RANGE tf_d3d12_desc_range(D3D12_DESCRIPTOR_RANGE_TYPE type,
                                                         UINT num_descriptors, UINT base_shader_reg,
                                                         UINT reg_space) {
    D3D12_DESCRIPTOR_RANGE r = {
        .RangeType = type,
        .NumDescriptors = num_descriptors,
        .BaseShaderRegister = base_shader_reg,
        .RegisterSpace = reg_space,
        .OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND,
    };
    return r;
}

TF_NODISCARD static inline tf_result tf_d3d12_create_root_sig(ID3D12Device* dev,
                                                              const D3D12_ROOT_SIGNATURE_DESC* desc,
                                                              ID3D12RootSignature** out_rs) {
    if (!dev || !desc || !out_rs) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_d3d12_create_root_sig invalid args");
    }
    *out_rs = NULL;

    tf_result res = TF_OK;
    ID3DBlob* sig_blob = NULL;
    ID3DBlob* err_blob = NULL;
    const HRESULT hr_ser =
        D3D12SerializeRootSignature(desc, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob);
    if (FAILED(hr_ser)) {
        const char* msg =
            err_blob ? (const char*)ID3D10Blob_GetBufferPointer(err_blob) : "unknown error";
        TF_SET_ERROR(res, TF_ERR_D3D12, "D3D12SerializeRootSignature failed: %s", msg);
        goto cleanup;
    }

    const HRESULT hr_create = ID3D12Device_CreateRootSignature(
        dev, 0u, ID3D10Blob_GetBufferPointer(sig_blob), ID3D10Blob_GetBufferSize(sig_blob),
        &IID_ID3D12RootSignature, (void**)out_rs);
    if (FAILED(hr_create)) {
        TF_SET_ERROR(res, TF_ERR_D3D12, "CreateRootSignature failed (hr=0x%08lx)",
                     (unsigned long)hr_create);
        goto cleanup;
    }

cleanup:
    TF_RELEASE(err_blob);
    TF_RELEASE(sig_blob);
    return res;
}

#endif /* TF_RHI_HELPERS_H */
