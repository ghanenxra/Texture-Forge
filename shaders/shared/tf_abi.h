#ifndef TF_SHADER_SHARED_ABI_H
#define TF_SHADER_SHARED_ABI_H

/*
 * Single source of truth ABI bridge included by both C17 host code and HLSL SM 6.6 shaders.
 * Matrix contract: matrices are row-major in C; DXC MUST be invoked with -Zpr so HLSL matches.
 */

#define TF_MAX_ROOT_CONSTANTS_DWORDS 16u

#ifdef __HLSL_VERSION

#define TF_UINT uint
#define TF_INT int
#define TF_FLOAT float
#define TF_FLOAT2 float2
#define TF_FLOAT3 float3
#define TF_FLOAT4 float4
#define TF_PASTE2(a, b) a##b
#define TF_PASTE(a, b) TF_PASTE2(a, b)
#define TF_STATIC_ASSERT(cond, msg)                                                                \
    static const int TF_PASTE(_tf_hlsl_sa_, __LINE__)[(cond) ? 1 : -1] = {1}
#define TF_INLINE
#define TF_CBUFFER_BEGIN(name, reg) cbuffer name : register(reg) {
#define TF_CBUFFER_END                                                                             \
    }                                                                                              \
    ;

#else

#include <stdalign.h>
#include <stdint.h>

#define TF_UINT uint32_t
#define TF_INT int32_t
#define TF_FLOAT float

typedef struct tf_float2 {
    float x;
    float y;
} tf_float2;

typedef struct tf_float3 {
    float x;
    float y;
    float z;
} tf_float3;

typedef struct tf_float4 {
    alignas(16) float x;
    float y;
    float z;
    float w;
} tf_float4;

#define TF_FLOAT2 tf_float2
#define TF_FLOAT3 tf_float3
#define TF_FLOAT4 tf_float4
#define TF_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#define TF_INLINE static inline

#endif /* __HLSL_VERSION */

typedef enum tf_blend_mode {
    TF_BLEND_NORMAL = 0,
    TF_BLEND_MULTIPLY = 1,
    TF_BLEND_SCREEN = 2,
    TF_BLEND_OVERLAY = 3,
    TF_BLEND_ADD = 4,
    TF_BLEND_SOFT_LIGHT = 5
} tf_blend_mode;

typedef enum tf_generator_id {
    TF_GEN_VORONOI = 0,
    TF_GEN_SIMPLEX_4D = 1,
    TF_GEN_PERLIN_PERIODIC = 2,
    TF_GEN_CELLULAR = 3,
    TF_GEN_BRICK = 4,
    TF_GEN_HEXAGON = 5
} tf_generator_id;

typedef enum tf_channel_source {
    TF_CHAN_RED = 0,
    TF_CHAN_GREEN = 1,
    TF_CHAN_BLUE = 2,
    TF_CHAN_ALPHA = 3,
    TF_CHAN_LUMINANCE = 4,
    TF_CHAN_ZERO = 5,
    TF_CHAN_ONE = 6
} tf_channel_source;

#endif /* TF_SHADER_SHARED_ABI_H */
