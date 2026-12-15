#ifndef TF_RHI_DXC_REFLECT_H
#define TF_RHI_DXC_REFLECT_H

#include "core/tf_result.h"

#include <stddef.h>
#include <stdint.h>

typedef struct tf_shader_binding_info {
    char name[64];
    uint32_t type; /* D3D_SHADER_INPUT_TYPE */
    uint32_t bind_point;
    uint32_t bind_space;
    uint32_t bind_count;
} tf_shader_binding_info;

typedef struct tf_shader_cbuffer_info {
    char name[64];
    uint32_t byte_size;
    uint32_t variable_count;
} tf_shader_cbuffer_info;

#define TF_MAX_REFLECT_BINDINGS 16u
#define TF_MAX_REFLECT_CBUFFERS 8u

typedef struct tf_shader_reflection_summary {
    uint32_t threadgroup_x;
    uint32_t threadgroup_y;
    uint32_t threadgroup_z;
    uint32_t cbuffer_count;
    tf_shader_cbuffer_info cbuffers[TF_MAX_REFLECT_CBUFFERS];
    uint32_t binding_count;
    tf_shader_binding_info bindings[TF_MAX_REFLECT_BINDINGS];
} tf_shader_reflection_summary;

TF_NODISCARD tf_result tf_dxc_reflect_cs(const void* dxil_bytes, size_t dxil_size,
                                         const wchar_t* optional_dxc_dir,
                                         tf_shader_reflection_summary* out_summary);

#endif /* TF_RHI_DXC_REFLECT_H */
