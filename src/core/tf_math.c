#include "core/tf_math.h"

#include <immintrin.h>
#include <intrin.h>
#include <math.h>
#include <stdint.h>

#if defined(__clang__)
#define TF_TARGET_SSE41 __attribute__((target("sse4.1")))
#define TF_TARGET_AVX2 __attribute__((target("avx2")))
#else
#define TF_TARGET_SSE41
#define TF_TARGET_AVX2
#endif

static bool detect_avx2_once(void) {
    int cpu_info[4] = {0};
    __cpuid(cpu_info, 0);
    if (cpu_info[0] < 7) {
        return false;
    }
    __cpuid(cpu_info, 1);
    const bool osxsave = (cpu_info[2] & (1 << 27)) != 0;
    const bool avx = (cpu_info[2] & (1 << 28)) != 0;
    if (!osxsave || !avx) {
        return false;
    }
    const unsigned long long xcr0 = _xgetbv(0);
    if ((xcr0 & 0x6ULL) != 0x6ULL) {
        return false;
    }
    __cpuidex(cpu_info, 7, 0);
    return (cpu_info[1] & (1 << 5)) != 0;
}

tf_simd_isa tf_math_detect_simd(void) { return detect_avx2_once() ? TF_SIMD_AVX2 : TF_SIMD_SSE41; }

bool tf_math_has_avx2(void) { return tf_math_detect_simd() == TF_SIMD_AVX2; }

tf_mat4 tf_mat4_identity(void) {
    tf_mat4 out = {.m = {{1.0f, 0.0f, 0.0f, 0.0f},
                         {0.0f, 1.0f, 0.0f, 0.0f},
                         {0.0f, 0.0f, 1.0f, 0.0f},
                         {0.0f, 0.0f, 0.0f, 1.0f}}};
    return out;
}

TF_TARGET_SSE41 tf_mat4 tf_mat4_mul(const tf_mat4* a, const tf_mat4* b) {
    tf_mat4 out = {0};
    const __m128 b0 = _mm_load_ps(b->m[0]);
    const __m128 b1 = _mm_load_ps(b->m[1]);
    const __m128 b2 = _mm_load_ps(b->m[2]);
    const __m128 b3 = _mm_load_ps(b->m[3]);
    for (int r = 0; r < 4; ++r) {
        const __m128 a0 = _mm_set1_ps(a->m[r][0]);
        const __m128 a1 = _mm_set1_ps(a->m[r][1]);
        const __m128 a2 = _mm_set1_ps(a->m[r][2]);
        const __m128 a3 = _mm_set1_ps(a->m[r][3]);
        __m128 row = _mm_mul_ps(a0, b0);
        row = _mm_add_ps(row, _mm_mul_ps(a1, b1));
        row = _mm_add_ps(row, _mm_mul_ps(a2, b2));
        row = _mm_add_ps(row, _mm_mul_ps(a3, b3));
        _mm_store_ps(out.m[r], row);
    }
    return out;
}

tf_vec4 tf_mat4_mul_vec4(const tf_mat4* m, tf_vec4 v) {
    /* Row-major vector * matrix convention matching HLSL mul(v, M) with -Zpr. */
    tf_vec4 out;
    out.x = v.x * m->m[0][0] + v.y * m->m[1][0] + v.z * m->m[2][0] + v.w * m->m[3][0];
    out.y = v.x * m->m[0][1] + v.y * m->m[1][1] + v.z * m->m[2][1] + v.w * m->m[3][1];
    out.z = v.x * m->m[0][2] + v.y * m->m[1][2] + v.z * m->m[2][2] + v.w * m->m[3][2];
    out.w = v.x * m->m[0][3] + v.y * m->m[1][3] + v.z * m->m[2][3] + v.w * m->m[3][3];
    return out;
}

tf_mat4 tf_mat4_translate(tf_vec3 t) {
    tf_mat4 out = tf_mat4_identity();
    out.m[3][0] = t.x;
    out.m[3][1] = t.y;
    out.m[3][2] = t.z;
    return out;
}

tf_vec3 tf_vec3_add(tf_vec3 a, tf_vec3 b) {
    tf_vec3 r = {a.x + b.x, a.y + b.y, a.z + b.z};
    return r;
}

tf_vec3 tf_vec3_sub(tf_vec3 a, tf_vec3 b) {
    tf_vec3 r = {a.x - b.x, a.y - b.y, a.z - b.z};
    return r;
}

float tf_vec3_dot(tf_vec3 a, tf_vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

tf_vec3 tf_vec3_cross(tf_vec3 a, tf_vec3 b) {
    tf_vec3 r = {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
    return r;
}

tf_vec3 tf_vec3_normalize(tf_vec3 v) {
    const float len_sq = tf_vec3_dot(v, v);
    if (len_sq <= 1e-12f) {
        tf_vec3 zero = {0.0f, 0.0f, 0.0f};
        return zero;
    }
    const float inv = 1.0f / sqrtf(len_sq);
    tf_vec3 r = {v.x * inv, v.y * inv, v.z * inv};
    return r;
}

tf_mat4 tf_mat4_look_at_lh(tf_vec3 eye, tf_vec3 target, tf_vec3 up) {
    const tf_vec3 zaxis = tf_vec3_normalize(tf_vec3_sub(target, eye));
    const tf_vec3 xaxis = tf_vec3_normalize(tf_vec3_cross(up, zaxis));
    const tf_vec3 yaxis = tf_vec3_cross(zaxis, xaxis);

    tf_mat4 out = tf_mat4_identity();
    out.m[0][0] = xaxis.x;
    out.m[1][0] = xaxis.y;
    out.m[2][0] = xaxis.z;
    out.m[3][0] = -tf_vec3_dot(xaxis, eye);

    out.m[0][1] = yaxis.x;
    out.m[1][1] = yaxis.y;
    out.m[2][1] = yaxis.z;
    out.m[3][1] = -tf_vec3_dot(yaxis, eye);

    out.m[0][2] = zaxis.x;
    out.m[1][2] = zaxis.y;
    out.m[2][2] = zaxis.z;
    out.m[3][2] = -tf_vec3_dot(zaxis, eye);
    return out;
}

tf_mat4 tf_mat4_perspective_lh(float fov_y_rad, float aspect, float zn, float zf) {
    const float y_scale = 1.0f / tanf(0.5f * fov_y_rad);
    const float x_scale = y_scale / aspect;
    const float q = zf / (zf - zn);

    tf_mat4 out = {0};
    out.m[0][0] = x_scale;
    out.m[1][1] = y_scale;
    out.m[2][2] = q;
    out.m[2][3] = 1.0f;
    out.m[3][2] = -zn * q;
    return out;
}

TF_TARGET_SSE41 void tf_math_scale_bias_f32_sse41(float* dst, const float* src, size_t count,
                                                  float scale, float bias) {
    const __m128 vs = _mm_set1_ps(scale);
    const __m128 vb = _mm_set1_ps(bias);
    size_t i = 0u;
    for (; i + 4u <= count; i += 4u) {
        const __m128 x = _mm_loadu_ps(src + i);
        const __m128 y = _mm_add_ps(_mm_mul_ps(x, vs), vb);
        _mm_storeu_ps(dst + i, y);
    }
    for (; i < count; ++i) {
        dst[i] = src[i] * scale + bias;
    }
}

TF_TARGET_AVX2 void tf_math_scale_bias_f32_avx2(float* dst, const float* src, size_t count,
                                                float scale, float bias) {
    const __m256 vs = _mm256_set1_ps(scale);
    const __m256 vb = _mm256_set1_ps(bias);
    size_t i = 0u;
    for (; i + 8u <= count; i += 8u) {
        const __m256 x = _mm256_loadu_ps(src + i);
        const __m256 y = _mm256_add_ps(_mm256_mul_ps(x, vs), vb);
        _mm256_storeu_ps(dst + i, y);
    }
    _mm256_zeroupper();
    for (; i < count; ++i) {
        dst[i] = src[i] * scale + bias;
    }
}

void tf_math_scale_bias_f32(float* dst, const float* src, size_t count, float scale, float bias) {
    if (!dst || !src || count == 0u) {
        return;
    }
    if (tf_math_has_avx2()) {
        tf_math_scale_bias_f32_avx2(dst, src, count, scale, bias);
    } else {
        tf_math_scale_bias_f32_sse41(dst, src, count, scale, bias);
    }
}
