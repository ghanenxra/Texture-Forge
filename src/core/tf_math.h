#ifndef TF_CORE_MATH_H
#define TF_CORE_MATH_H

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * Row-major linear algebra & SIMD dispatch math library (SSE4.1 baseline + runtime AVX2).
 * Matrix contract: row-major (C mat4 matches HLSL compiled with DXC -Zpr).
 */

typedef struct tf_vec2 {
    float x;
    float y;
} tf_vec2;

typedef struct tf_vec3 {
    float x;
    float y;
    float z;
} tf_vec3;

typedef struct tf_vec4 {
    alignas(16) float x;
    float y;
    float z;
    float w;
} tf_vec4;

typedef struct tf_quat {
    float x;
    float y;
    float z;
    float w;
} tf_quat;

typedef struct tf_mat4 {
    alignas(16) float m[4][4];
} tf_mat4;

typedef enum tf_simd_isa { TF_SIMD_SSE41 = 1, TF_SIMD_AVX2 = 2 } tf_simd_isa;

tf_simd_isa tf_math_detect_simd(void);
bool tf_math_has_avx2(void);

tf_mat4 tf_mat4_identity(void);
tf_mat4 tf_mat4_mul(const tf_mat4* a, const tf_mat4* b);
tf_vec4 tf_mat4_mul_vec4(const tf_mat4* m, tf_vec4 v);
tf_mat4 tf_mat4_translate(tf_vec3 t);
tf_mat4 tf_mat4_look_at_lh(tf_vec3 eye, tf_vec3 target, tf_vec3 up);
tf_mat4 tf_mat4_perspective_lh(float fov_y_rad, float aspect, float zn, float zf);

tf_vec3 tf_vec3_add(tf_vec3 a, tf_vec3 b);
tf_vec3 tf_vec3_sub(tf_vec3 a, tf_vec3 b);
float tf_vec3_dot(tf_vec3 a, tf_vec3 b);
tf_vec3 tf_vec3_cross(tf_vec3 a, tf_vec3 b);
tf_vec3 tf_vec3_normalize(tf_vec3 v);

/* Runtime-dispatched SIMD buffer operation (SSE4.1 baseline vs AVX2). */
void tf_math_scale_bias_f32(float* dst, const float* src, size_t count, float scale, float bias);
void tf_math_scale_bias_f32_sse41(float* dst, const float* src, size_t count, float scale,
                                  float bias);
void tf_math_scale_bias_f32_avx2(float* dst, const float* src, size_t count, float scale,
                                 float bias);

#endif /* TF_CORE_MATH_H */
