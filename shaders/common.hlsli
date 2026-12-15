// ============================================================================
// common.hlsli — Shared constants, deterministic integer hashes, color helpers
// ============================================================================
#ifndef TEXTUREFORGE_COMMON_HLSLI
#define TEXTUREFORGE_COMMON_HLSLI

static const float TF_PI  = 3.14159265358979323846f;
static const float TF_TAU = 6.28318530717958647692f;

// Rec.709 linear luminance weights
float tf_luminance(float3 rgb) {
    return dot(rgb, float3(0.2126f, 0.7152f, 0.0722f));
}

// Deterministic PCG-style integer hash (zero trig-based precision drift across GPUs/WARP)
uint tf_hash_u32(uint v) {
    uint state = v * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

uint2 tf_hash_u32x2(uint2 p, uint seed) {
    uint h1 = tf_hash_u32(p.x ^ tf_hash_u32(p.y ^ seed));
    uint h2 = tf_hash_u32(p.y ^ tf_hash_u32(p.x + 0x9E3779B9u ^ seed));
    return uint2(h1, h2);
}

float tf_hash_unorm(uint2 p, uint seed) {
    return float(tf_hash_u32x2(p, seed).x & 0x00FFFFFFu) / 16777216.0f;
}

float2 tf_hash_unorm2(uint2 p, uint seed) {
    uint2 h = tf_hash_u32x2(p, seed);
    return float2(h & 0x00FFFFFFu) / 16777216.0f;
}

#endif // TEXTUREFORGE_COMMON_HLSLI
