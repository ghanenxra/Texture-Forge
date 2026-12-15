/*
 * Shader: m0_clear.hlsl
 * Purpose: M0 pipeline bring-up & C/HLSL ABI proof compute pass; mixes base RGBA with
 *          deterministic integer PCG hash values.
 * Inputs:
 *   - b0 (TF_M0ClearParams): 32-byte cbuffer (width, height, seed, time_or_mix, float4 color)
 * Outputs:
 *   - u0 (RWTexture2D<float4>): linear RGBA output surface
 * Threadgroup: [8, 8, 1]
 * Estimated Cost: ~0.04 ms @ 4K (memory-write bound)
 */

#include "shared/hash_noise.h"
#include "shared/m0_clear_abi.h"

RWTexture2D<float4> g_output : register(u0);

[numthreads(TF_M0_CLEAR_THREADGROUP_X, TF_M0_CLEAR_THREADGROUP_Y, 1)] void
main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x >= g_width || tid.y >= g_height) {
        return;
    }

    const uint hx = tf_pcg_hash2d(tid.x, tid.y, g_seed);
    const uint hy = tf_pcg_hash(hx ^ 0x9E3779B9u);
    const uint hz = tf_pcg_hash(hy ^ 0x85EBCA6Bu);

    const float4 noise =
        float4(tf_hash_to_unorm(hx), tf_hash_to_unorm(hy), tf_hash_to_unorm(hz), 1.0f);

    g_output[tid.xy] = lerp(g_color, noise, saturate(g_time_or_mix));
}
