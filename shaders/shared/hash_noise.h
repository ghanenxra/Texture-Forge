#ifndef TF_SHADER_SHARED_HASH_NOISE_H
#define TF_SHADER_SHARED_HASH_NOISE_H

#include "tf_abi.h"

/*
 * Deterministic integer hash functions compiled identically in C17 and HLSL SM 6.6.
 * Never uses trigonometric fract(sin(...)) hashing so CPU reference twins match GPU output.
 */

TF_INLINE TF_UINT tf_pcg_hash(TF_UINT v) {
    TF_UINT state = v * 747796405u + 2891336453u;
    TF_UINT word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

TF_INLINE TF_UINT tf_pcg_hash2d(TF_UINT x, TF_UINT y, TF_UINT seed) {
    TF_UINT h = tf_pcg_hash(x ^ (seed * 1664525u + 1013904223u));
    return tf_pcg_hash(h ^ (y * 2246822519u + 3266489917u));
}

TF_INLINE TF_UINT tf_pcg_hash3d(TF_UINT x, TF_UINT y, TF_UINT z, TF_UINT seed) {
    TF_UINT h = tf_pcg_hash2d(x, y, seed);
    return tf_pcg_hash(h ^ (z * 374761393u + 668265263u));
}

TF_INLINE TF_FLOAT tf_hash_to_unorm(TF_UINT h) {
    return (TF_FLOAT)(h >> 8u) * (1.0f / 16777216.0f);
}

#endif /* TF_SHADER_SHARED_HASH_NOISE_H */
