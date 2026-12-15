#ifndef TF_M0_CLEAR_ABI_H
#define TF_M0_CLEAR_ABI_H

#include "tf_abi.h"

#define TF_M0_CLEAR_CBUFFER_SLOT b0
#define TF_M0_CLEAR_UAV_SLOT u0
#define TF_M0_CLEAR_THREADGROUP_X 8u
#define TF_M0_CLEAR_THREADGROUP_Y 8u

#ifdef __HLSL_VERSION
struct TF_M0ClearParamsData {
    TF_UINT width;
    TF_UINT height;
    TF_UINT seed;
    TF_FLOAT time_or_mix;
    TF_FLOAT4 color;
};
TF_CBUFFER_BEGIN(TF_M0ClearParams, TF_M0_CLEAR_CBUFFER_SLOT)
TF_UINT g_width;
TF_UINT g_height;
TF_UINT g_seed;
TF_FLOAT g_time_or_mix;
TF_FLOAT4 g_color;
TF_CBUFFER_END
TF_STATIC_ASSERT(sizeof(TF_M0ClearParamsData) == 32u, "TF_M0ClearParamsData must stay 32 bytes");
#else
#include <stddef.h>

typedef struct TF_M0ClearParams {
    TF_UINT width;
    TF_UINT height;
    TF_UINT seed;
    TF_FLOAT time_or_mix;
    TF_FLOAT4 color;
} TF_M0ClearParams;

TF_STATIC_ASSERT(sizeof(TF_M0ClearParams) == 32u, "TF_M0ClearParams must stay 32 bytes");
TF_STATIC_ASSERT(offsetof(TF_M0ClearParams, width) == 0u, "width offset mismatch");
TF_STATIC_ASSERT(offsetof(TF_M0ClearParams, height) == 4u, "height offset mismatch");
TF_STATIC_ASSERT(offsetof(TF_M0ClearParams, seed) == 8u, "seed offset mismatch");
TF_STATIC_ASSERT(offsetof(TF_M0ClearParams, time_or_mix) == 12u, "time_or_mix offset mismatch");
TF_STATIC_ASSERT(offsetof(TF_M0ClearParams, color) == 16u, "color offset mismatch");
#endif

#endif /* TF_M0_CLEAR_ABI_H */
