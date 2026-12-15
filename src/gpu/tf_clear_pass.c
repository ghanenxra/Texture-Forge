#include "gpu/tf_clear_pass.h"

#include "rhi/rhi_helpers.h"
#include "tf_embedded_shaders.h"

#include <string.h>

struct tf_clear_pass {
    const tf_allocator* alloc;
    ID3D12RootSignature* root_sig;
    ID3D12PipelineState* pso;
};

TF_NODISCARD tf_result tf_clear_pass_create(const tf_allocator* alloc, ID3D12Device* device,
                                            tf_clear_pass** out_pass) {
    if (!device || !out_pass) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_clear_pass_create invalid args");
    }
    *out_pass = NULL;

    const tf_embedded_shader* sh = tf_shader_registry_find("m0_clear");
    if (!sh || !sh->data || sh->size == 0u) {
        TF_FAIL(TF_ERR_NOT_FOUND, "Embedded shader 'm0_clear' missing from bin2c registry");
    }

    const tf_allocator* a = alloc ? alloc : tf_mem_default_allocator();
    tf_result res = TF_OK;
    tf_clear_pass* pass = (tf_clear_pass*)TF_ALLOC(a, sizeof(tf_clear_pass));
    if (!pass) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Failed to allocate tf_clear_pass");
    }
    memset(pass, 0, sizeof(*pass));
    pass->alloc = a;

    const D3D12_DESCRIPTOR_RANGE uav_range =
        tf_d3d12_desc_range(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1u, 0u, 0u);
    D3D12_ROOT_PARAMETER root_params[2] = {0};
    root_params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    root_params[0].Constants.ShaderRegister = 0u;
    root_params[0].Constants.RegisterSpace = 0u;
    root_params[0].Constants.Num32BitValues = (UINT)(sizeof(TF_M0ClearParams) / 4u);
    root_params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    root_params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    root_params[1].DescriptorTable.NumDescriptorRanges = 1u;
    root_params[1].DescriptorTable.pDescriptorRanges = &uav_range;
    root_params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    const D3D12_ROOT_SIGNATURE_DESC rsd = {
        .NumParameters = 2u,
        .pParameters = root_params,
        .NumStaticSamplers = 0u,
        .pStaticSamplers = NULL,
        .Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE,
    };

    res = tf_d3d12_create_root_sig(device, &rsd, &pass->root_sig);
    if (res != TF_OK) {
        goto cleanup;
    }

    const D3D12_COMPUTE_PIPELINE_STATE_DESC pso_desc = {
        .pRootSignature = pass->root_sig,
        .CS = {.pShaderBytecode = sh->data, .BytecodeLength = (SIZE_T)sh->size},
        .NodeMask = 0u,
        .CachedPSO = {NULL, 0u},
        .Flags = D3D12_PIPELINE_STATE_FLAG_NONE,
    };

    const HRESULT hr = ID3D12Device_CreateComputePipelineState(
        device, &pso_desc, &IID_ID3D12PipelineState, (void**)&pass->pso);
    if (FAILED(hr)) {
        TF_SET_ERROR(res, TF_ERR_D3D12, "CreateComputePipelineState(m0_clear) failed (hr=0x%08lx)",
                     (unsigned long)hr);
        goto cleanup;
    }

    *out_pass = pass;
    return TF_OK;

cleanup:
    tf_clear_pass_destroy(pass);
    return res;
}

void tf_clear_pass_destroy(tf_clear_pass* pass) {
    if (!pass) {
        return;
    }
    TF_RELEASE(pass->pso);
    TF_RELEASE(pass->root_sig);
    const tf_allocator* a = pass->alloc;
    TF_FREE(a, pass);
}

void tf_clear_pass_dispatch(const tf_clear_pass* pass, ID3D12GraphicsCommandList* cmd,
                            D3D12_GPU_DESCRIPTOR_HANDLE uav_gpu, const TF_M0ClearParams* params) {
    if (!pass || !cmd || !params || params->width == 0u || params->height == 0u) {
        return;
    }
    ID3D12GraphicsCommandList_SetComputeRootSignature(cmd, pass->root_sig);
    ID3D12GraphicsCommandList_SetPipelineState(cmd, pass->pso);
    ID3D12GraphicsCommandList_SetComputeRoot32BitConstants(
        cmd, 0u, (UINT)(sizeof(TF_M0ClearParams) / 4u), params, 0u);
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(cmd, 1u, uav_gpu);

    const UINT gx = (params->width + TF_M0_CLEAR_THREADGROUP_X - 1u) / TF_M0_CLEAR_THREADGROUP_X;
    const UINT gy = (params->height + TF_M0_CLEAR_THREADGROUP_Y - 1u) / TF_M0_CLEAR_THREADGROUP_Y;
    ID3D12GraphicsCommandList_Dispatch(cmd, gx, gy, 1u);
}
