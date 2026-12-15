// ============================================================================
// m0_clear.hlsl — M0 compute pipeline smoke & deterministic pattern shader
// Purpose : Verify offline DXC SM 6.6 build, root-constant binding, and RWTexture2D write.
// Inputs  : ClearParams root constants (width, height, seed, fill_color)
// Outputs : g_output (RWTexture2D<float4>, u0, RGBA16F)
// Cost    : ~0.1 ms @ 4K (8x8 threadgroup, 1 UAV store/pixel)
// ============================================================================
#include "common.hlsli"

struct ClearParams {
    uint width;
    uint height;
    uint seed;
    float time_or_mix;
    float4 color;
};

ConstantBuffer<ClearParams> g_params : register(b0);
RWTexture2D<float4> g_output : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= g_params.width || dtid.y >= g_params.height) {
        return;
    }

    float n = tf_hash_unorm(dtid.xy, g_params.seed);
    float3 rgb = lerp(g_params.color.rgb, float3(n, n, n), g_params.time_or_mix);
    g_output[dtid.xy] = float4(rgb, g_params.color.a);
}
