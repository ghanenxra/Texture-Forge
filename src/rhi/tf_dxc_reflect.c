#include "rhi/tf_dxc_reflect.h"

#include "rhi/c_abi.h"
#include "rhi/dxc_c_abi.h"

#include <stdio.h>
#include <string.h>

static HMODULE load_dxcompiler_module(const wchar_t* optional_dxc_dir) {
    HMODULE mod = LoadLibraryW(L"dxcompiler.dll");
    if (mod) {
        return mod;
    }
    if (optional_dxc_dir && optional_dxc_dir[0] != L'\0') {
        wchar_t path[MAX_PATH];
        const int n =
            _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%s\\dxcompiler.dll", optional_dxc_dir);
        if (n > 0) {
            mod = LoadLibraryW(path);
            if (mod) {
                return mod;
            }
        }
    }
    const wchar_t* sdk_fallback =
        L"C:\\Program Files (x86)\\Windows Kits\\10\\bin\\10.0.26100.0\\x64\\dxcompiler.dll";
    return LoadLibraryW(sdk_fallback);
}

static void copy_trunc(char* dst, size_t dst_cap, const char* src) {
    if (!dst || dst_cap == 0u) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    (void)snprintf(dst, dst_cap, "%s", src);
}

TF_NODISCARD tf_result tf_dxc_reflect_cs(const void* dxil_bytes, size_t dxil_size,
                                         const wchar_t* optional_dxc_dir,
                                         tf_shader_reflection_summary* out_summary) {
    if (!dxil_bytes || dxil_size == 0u || !out_summary) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_dxc_reflect_cs invalid arguments");
    }
    memset(out_summary, 0, sizeof(*out_summary));

    tf_result res = TF_OK;
    HMODULE dxc_dll = NULL;
    tf_idxc_utils* utils = NULL;
    ID3D12ShaderReflection* refl = NULL;

    dxc_dll = load_dxcompiler_module(optional_dxc_dir);
    if (!dxc_dll) {
        TF_SET_ERROR(res, TF_ERR_NOT_FOUND, "Unable to locate dxcompiler.dll for DXIL reflection");
        goto cleanup;
    }

    FARPROC raw_proc = GetProcAddress(dxc_dll, "DxcCreateInstance");
    if (!raw_proc) {
        TF_SET_ERROR(res, TF_ERR_SHADER_REFLECT, "DxcCreateInstance missing from dxcompiler.dll");
        goto cleanup;
    }

    tf_dxc_create_instance_fn create_inst = NULL;
    memcpy(&create_inst, &raw_proc, sizeof(create_inst));

    HRESULT hr = create_inst(&TF_CLSID_DxcUtils, &TF_IID_IDxcUtils, (void**)&utils);
    if (FAILED(hr) || !utils) {
        TF_SET_ERROR(res, TF_ERR_SHADER_REFLECT, "DxcCreateInstance(IDxcUtils) failed (hr=0x%08lx)",
                     (unsigned long)hr);
        goto cleanup;
    }

    const tf_dxc_buffer buf = {
        .ptr = dxil_bytes,
        .size = (SIZE_T)dxil_size,
        .encoding = 0u,
    };
    hr =
        utils->lpVtbl->CreateReflection(utils, &buf, &TF_IID_ID3D12ShaderReflection, (void**)&refl);
    if (FAILED(hr) || !refl) {
        TF_SET_ERROR(res, TF_ERR_SHADER_REFLECT, "IDxcUtils::CreateReflection failed (hr=0x%08lx)",
                     (unsigned long)hr);
        goto cleanup;
    }

    D3D12_SHADER_DESC sd = {0};
    hr = refl->lpVtbl->GetDesc(refl, &sd);
    if (FAILED(hr)) {
        TF_SET_ERROR(res, TF_ERR_SHADER_REFLECT, "ID3D12ShaderReflection::GetDesc failed");
        goto cleanup;
    }

    (void)refl->lpVtbl->GetThreadGroupSize(refl, &out_summary->threadgroup_x,
                                           &out_summary->threadgroup_y,
                                           &out_summary->threadgroup_z);

    const uint32_t cb_n =
        sd.ConstantBuffers < TF_MAX_REFLECT_CBUFFERS ? sd.ConstantBuffers : TF_MAX_REFLECT_CBUFFERS;
    out_summary->cbuffer_count = cb_n;
    for (uint32_t i = 0u; i < cb_n; ++i) {
        ID3D12ShaderReflectionConstantBuffer* cb = refl->lpVtbl->GetConstantBufferByIndex(refl, i);
        if (cb) {
            D3D12_SHADER_BUFFER_DESC bd = {0};
            if (SUCCEEDED(cb->lpVtbl->GetDesc(cb, &bd))) {
                copy_trunc(out_summary->cbuffers[i].name, sizeof(out_summary->cbuffers[i].name),
                           bd.Name);
                out_summary->cbuffers[i].byte_size = bd.Size;
                out_summary->cbuffers[i].variable_count = bd.Variables;
            }
        }
    }

    const uint32_t bind_n =
        sd.BoundResources < TF_MAX_REFLECT_BINDINGS ? sd.BoundResources : TF_MAX_REFLECT_BINDINGS;
    out_summary->binding_count = bind_n;
    for (uint32_t i = 0u; i < bind_n; ++i) {
        D3D12_SHADER_INPUT_BIND_DESC ibd = {0};
        if (SUCCEEDED(refl->lpVtbl->GetResourceBindingDesc(refl, i, &ibd))) {
            copy_trunc(out_summary->bindings[i].name, sizeof(out_summary->bindings[i].name),
                       ibd.Name);
            out_summary->bindings[i].type = (uint32_t)ibd.Type;
            out_summary->bindings[i].bind_point = ibd.BindPoint;
            out_summary->bindings[i].bind_space = ibd.Space;
            out_summary->bindings[i].bind_count = ibd.BindCount;
        }
    }

cleanup:
    TF_RELEASE(refl);
    TF_RELEASE(utils);
    if (dxc_dll) {
        FreeLibrary(dxc_dll);
    }
    return res;
}
