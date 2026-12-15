#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_height;
uniform vec2 u_texel_size;
uniform float u_radius;
uniform float u_strength;
uniform float u_bias;
uniform float u_height_scale;

const float TAU = 6.28318530718;
const int NUM_DIRS = 12;
const int NUM_STEPS = 8;

// Seamless 4x4 Bayer dither aligned to pixel grid (exact periodic on 512/1024/2048/4096)
float bayer4(vec2 px) {
    int x = int(mod(px.x, 4.0));
    int y = int(mod(px.y, 4.0));
    int idx = x + y * 4;
    const float m[16] = float[16](
        0.0 / 16.0,  8.0 / 16.0,  2.0 / 16.0, 10.0 / 16.0,
       12.0 / 16.0,  4.0 / 16.0, 14.0 / 16.0,  6.0 / 16.0,
        3.0 / 16.0, 11.0 / 16.0,  1.0 / 16.0,  9.0 / 16.0,
       15.0 / 16.0,  7.0 / 16.0, 13.0 / 16.0,  5.0 / 16.0
    );
    return m[idx];
}

void main() {
    if (u_strength <= 0.001) {
        frag_color = vec4(1.0);
        return;
    }

    float h0 = texture(u_height, v_uv).r;
    vec2 px = floor(v_uv / u_texel_size);
    float dither = bayer4(px);
    float angle_offset = dither * (TAU / float(NUM_DIRS));

    float bias_sin = sin(clamp(u_bias, 0.0, 0.95) * 1.5707963);
    float occ_sum = 0.0;
    float h_scale = u_height_scale * 0.14;

    for (int d = 0; d < NUM_DIRS; ++d) {
        float ang = (float(d) / float(NUM_DIRS)) * TAU + angle_offset;
        vec2 dir = vec2(cos(ang), sin(ang));
        float max_sin = bias_sin;

        for (int s = 1; s <= NUM_STEPS; ++s) {
            float frac = min(1.0, (float(s) - 0.15 + 0.3 * dither) / float(NUM_STEPS));
            float t = frac * frac * 0.45 + frac * 0.55;
            float dist = max(1.0e-5, t * u_radius);
            float hs = texture(u_height, v_uv + dir * dist).r;
            float dh = (hs - h0) * h_scale;
            float horizon_sin = dh / sqrt(dh * dh + dist * dist);
            float atten = 1.0 - 0.65 * t * t;
            max_sin = max(max_sin, horizon_sin * atten);
        }

        occ_sum += max(0.0, max_sin - bias_sin);
    }

    float occ = (occ_sum / float(NUM_DIRS)) * u_strength * 2.1;
    float ao = clamp(1.0 - occ, 0.0, 1.0);
    frag_color = vec4(ao, ao, ao, 1.0);
}
