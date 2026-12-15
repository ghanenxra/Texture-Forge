#version 330 core

in vec2 v_uv;
out vec4 frag_color;

// Category: 0=Voronoi, 1=Noise, 2=Cellular, 3=Brick, 4=Hexagon
uniform int u_category;
// VoronoiMode: 0=F1, 1=F2, 2=F2-F1, 3=EdgeDistance, 4=Smooth
uniform int u_voronoi_mode;
// NoiseMode: 0=fBm(Perlin), 1=Perlin, 2=Simplex
uniform int u_noise_mode;

uniform float u_scale;
uniform float u_randomness;
uniform float u_seed;
uniform float u_distortion;

uniform int u_octaves;
uniform float u_lacunarity;
uniform float u_gain;

uniform int u_columns;
uniform int u_rows;
uniform float u_mortar_width;
uniform float u_bevel;
uniform float u_row_offset;
uniform float u_smoothness;

const float TAU = 6.28318530718;

// ---------------------------------------------------------------------------
// Periodic Hashing (100% seamless modulo `period`)
// ---------------------------------------------------------------------------
vec2 wrap_cell(vec2 c, vec2 period) {
    vec2 snapped = floor(c + 0.5);
    return mod(mod(snapped, period) + period, period);
}

float hash21_periodic(vec2 p, vec2 period, float seed) {
    p = wrap_cell(p, period);
    vec3 p3 = fract(vec3(p.xyx) * 0.1031 + seed * 0.0173);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

vec2 hash22_periodic(vec2 p, vec2 period, float seed) {
    p = wrap_cell(p, period);
    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973) + seed * 0.0137);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz) * p3.zy);
}

// ---------------------------------------------------------------------------
// 4D Simplex Noise (Ashima/Gustavson) on Clifford Torus -> 100% Seamless
// ---------------------------------------------------------------------------
vec4 mod289(vec4 x) { return x - floor(x * (1.0 / 289.0)) * 289.0; }
float mod289(float x) { return x - floor(x * (1.0 / 289.0)) * 289.0; }
vec4 permute(vec4 x) { return mod289(((x * 34.0) + 10.0) * x); }
float permute(float x) { return mod289(((x * 34.0) + 10.0) * x); }
vec4 taylorInvSqrt(vec4 r) { return 1.79284291400159 - 0.85373472095314 * r; }
float taylorInvSqrt(float r) { return 1.79284291400159 - 0.85373472095314 * r; }

vec4 grad4(float j, vec4 ip) {
    const vec4 ones = vec4(1.0, 1.0, 1.0, -1.0);
    vec4 p, s;
    p.xyz = floor(fract(vec3(j) * ip.xyz) * 7.0) * ip.z - 1.0;
    p.w = 1.5 - dot(abs(p.xyz), ones.xyz);
    s = vec4(lessThan(p, vec4(0.0)));
    p.xyz = p.xyz + (s.xyz * 2.0 - 1.0) * s.www;
    return p;
}

float snoise4(vec4 v) {
    const vec4 C = vec4(
        0.138196601125011,
        0.276393202250021,
        0.414589803375032,
       -0.447213595499958
    );
    vec4 i = floor(v + dot(v, vec4(0.309016994374947451)));
    vec4 x0 = v - i + dot(i, C.xxxx);

    vec4 i0;
    vec3 isX = step(x0.yzw, x0.xxx);
    vec3 isYZ = step(x0.zww, x0.yyz);
    i0.x = isX.x + isX.y + isX.z;
    i0.yzw = 1.0 - isX;
    i0.y += isYZ.x + isYZ.y;
    i0.zw += 1.0 - isYZ.xy;
    i0.z += isYZ.z;
    i0.w += 1.0 - isYZ.z;

    vec4 i3 = clamp(i0, 0.0, 1.0);
    vec4 i2 = clamp(i0 - 1.0, 0.0, 1.0);
    vec4 i1 = clamp(i0 - 2.0, 0.0, 1.0);

    vec4 x1 = x0 - i1 + C.xxxx;
    vec4 x2 = x0 - i2 + C.yyyy;
    vec4 x3 = x0 - i3 + C.zzzz;
    vec4 x4 = x0 + C.wwww;

    i = mod289(i);
    float j0 = permute(permute(permute(permute(i.w) + i.z) + i.y) + i.x);
    vec4 j1 = permute(permute(permute(permute(
        i.w + vec4(i1.w, i2.w, i3.w, 1.0))
      + i.z + vec4(i1.z, i2.z, i3.z, 1.0))
      + i.y + vec4(i1.y, i2.y, i3.y, 1.0))
      + i.x + vec4(i1.x, i2.x, i3.x, 1.0));

    vec4 ip = vec4(1.0 / 294.0, 1.0 / 49.0, 1.0 / 7.0, 0.0);
    vec4 p0 = grad4(j0, ip);
    vec4 p1 = grad4(j1.x, ip);
    vec4 p2 = grad4(j1.y, ip);
    vec4 p3 = grad4(j1.z, ip);
    vec4 p4 = grad4(j1.w, ip);

    vec4 norm = taylorInvSqrt(vec4(dot(p0, p0), dot(p1, p1), dot(p2, p2), dot(p3, p3)));
    p0 *= norm.x;
    p1 *= norm.y;
    p2 *= norm.z;
    p3 *= norm.w;
    p4 *= taylorInvSqrt(dot(p4, p4));

    vec3 m0 = max(0.6 - vec3(dot(x0, x0), dot(x1, x1), dot(x2, x2)), 0.0);
    vec2 m1 = max(0.6 - vec2(dot(x3, x3), dot(x4, x4)), 0.0);
    m0 = m0 * m0;
    m1 = m1 * m1;
    return 49.0 * (
        dot(m0 * m0, vec3(dot(p0, x0), dot(p1, x1), dot(p2, x2))) +
        dot(m1 * m1, vec2(dot(p3, x3), dot(p4, x4)))
    );
}

float seamless_simplex(vec2 uv, float freq, float seed) {
    float r = max(0.25, freq) / TAU;
    vec4 seed_off = vec4(
        fract(seed * 0.137) * 37.0,
        fract(seed * 0.293) * 53.0,
        fract(seed * 0.419) * 71.0,
        fract(seed * 0.571) * 89.0
    );
    vec4 p4 = vec4(cos(TAU * uv.x), sin(TAU * uv.x), cos(TAU * uv.y), sin(TAU * uv.y)) * r + seed_off;
    return snoise4(p4);
}

// ---------------------------------------------------------------------------
// 2D Periodic Perlin Gradient Noise
// ---------------------------------------------------------------------------
vec2 grad2_periodic(vec2 cell, vec2 period, float seed) {
    float ang = hash21_periodic(cell, period, seed) * TAU;
    return vec2(cos(ang), sin(ang));
}

float pnoise2_periodic(vec2 p, vec2 period, float seed) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);

    float n00 = dot(grad2_periodic(i + vec2(0.0, 0.0), period, seed), f - vec2(0.0, 0.0));
    float n10 = dot(grad2_periodic(i + vec2(1.0, 0.0), period, seed), f - vec2(1.0, 0.0));
    float n01 = dot(grad2_periodic(i + vec2(0.0, 1.0), period, seed), f - vec2(0.0, 1.0));
    float n11 = dot(grad2_periodic(i + vec2(1.0, 1.0), period, seed), f - vec2(1.0, 1.0));

    return mix(mix(n00, n10, u.x), mix(n01, n11, u.x), u.y) * 1.41421356;
}

vec2 seamless_warp(vec2 uv, float amount, float freq, float seed) {
    if (amount <= 0.0001) {
        return uv;
    }
    float wx = seamless_simplex(uv, freq, seed + 11.3) * 0.65 +
               seamless_simplex(uv, freq * 2.0, seed + 29.7) * 0.35;
    float wy = seamless_simplex(uv, freq, seed + 47.1) * 0.65 +
               seamless_simplex(uv, freq * 2.0, seed + 73.9) * 0.35;
    return fract(uv + vec2(wx, wy) * (amount * 0.09));
}

// ---------------------------------------------------------------------------
// Voronoi & Cellular
// ---------------------------------------------------------------------------
vec3 eval_voronoi(vec2 uv) {
    float period = max(1.0, round(u_scale));
    vec2 p = uv * period;
    vec2 ip = floor(p);
    vec2 fp = fract(p);

    float d1 = 8.0;
    float d2 = 8.0;
    vec2 mr = vec2(0.0);
    vec2 mc = vec2(0.0);
    float smooth_sum = 0.0;
    float k_smooth = mix(28.0, 3.5, clamp(u_smoothness, 0.0, 1.0));

    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            vec2 g = vec2(float(i), float(j));
            vec2 o = hash22_periodic(ip + g, vec2(period), u_seed);
            vec2 jitter = 0.5 + u_randomness * (o - 0.5);
            vec2 r = g + jitter - fp;
            float d = length(r);
            smooth_sum += exp(-k_smooth * d);
            if (d < d1) {
                d2 = d1;
                d1 = d;
                mr = r;
                mc = g;
            } else if (d < d2) {
                d2 = d;
            }
        }
    }

    float cell_rand = hash21_periodic(ip + mc, vec2(period), u_seed + 17.0);
    float smooth_val = clamp(-log(max(smooth_sum, 1.0e-6)) / k_smooth, 0.0, 1.0);

    float edge_dist = 8.0;
    if (u_voronoi_mode == 3) {
        for (int j = -2; j <= 2; ++j) {
            for (int i = -2; i <= 2; ++i) {
                vec2 g = mc + vec2(float(i), float(j));
                vec2 o = hash22_periodic(ip + g, vec2(period), u_seed);
                vec2 jitter = 0.5 + u_randomness * (o - 0.5);
                vec2 r = g + jitter - fp;
                vec2 diff = r - mr;
                if (dot(diff, diff) > 1.0e-6) {
                    edge_dist = min(edge_dist, dot(0.5 * (mr + r), normalize(diff)));
                }
            }
        }
    }

    float h = 0.0;
    if (u_voronoi_mode == 0) {
        h = clamp(d1, 0.0, 1.0);
    } else if (u_voronoi_mode == 1) {
        h = clamp(d2 / 1.41421356, 0.0, 1.0);
    } else if (u_voronoi_mode == 2) {
        h = clamp(d2 - d1, 0.0, 1.0);
    } else if (u_voronoi_mode == 3) {
        h = clamp(edge_dist * 2.0, 0.0, 1.0);
    } else {
        h = smooth_val;
    }

    return vec3(h, cell_rand, clamp(d2 - d1, 0.0, 1.0));
}

vec3 eval_cellular(vec2 uv) {
    float period = max(1.0, round(u_scale));
    vec2 p = uv * period;
    vec2 ip = floor(p);
    vec2 fp = fract(p);

    float d1 = 8.0;
    float d2 = 8.0;
    vec2 mc = vec2(0.0);

    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            vec2 g = vec2(float(i), float(j));
            vec2 o = hash22_periodic(ip + g, vec2(period), u_seed);
            vec2 jitter = 0.5 + u_randomness * (o - 0.5);
            vec2 r = g + jitter - fp;
            float d = length(r);
            if (d < d1) {
                d2 = d1;
                d1 = d;
                mc = g;
            } else if (d < d2) {
                d2 = d;
            }
        }
    }

    float cell_rand = hash21_periodic(ip + mc, vec2(period), u_seed + 19.0);
    float dome = clamp(1.0 - d1 * 1.35, 0.0, 1.0);
    float border = smoothstep(0.0, max(0.02, u_smoothness * 0.9), d2 - d1);
    float h = pow(dome, mix(0.65, 1.85, clamp(u_smoothness, 0.0, 1.0))) * border;
    return vec3(clamp(h, 0.0, 1.0), cell_rand, border);
}

// ---------------------------------------------------------------------------
// Noise (fBm / Perlin / Simplex)
// ---------------------------------------------------------------------------
vec3 eval_noise(vec2 uv) {
    float val = 0.0;

    if (u_noise_mode == 0) {
        // fBm (2D Periodic Perlin)
        float amp = 0.5;
        float norm = 0.0;
        float freq = max(1.0, round(u_scale));
        for (int o = 0; o < 8; ++o) {
            if (o >= u_octaves) {
                break;
            }
            float p_oct = max(1.0, round(freq));
            val += amp * pnoise2_periodic(uv * p_oct, vec2(p_oct), u_seed + float(o) * 31.7);
            norm += amp;
            freq *= u_lacunarity;
            amp *= u_gain;
        }
        val = (val / max(norm, 1.0e-5)) * 0.5 + 0.5;
    } else if (u_noise_mode == 1) {
        // Single-octave 2D Periodic Perlin
        float p_oct = max(1.0, round(u_scale));
        val = pnoise2_periodic(uv * p_oct, vec2(p_oct), u_seed) * 0.5 + 0.5;
    } else {
        // Multi-octave or single-octave 4D Torus Simplex
        float amp = 0.5;
        float norm = 0.0;
        float freq = max(0.5, u_scale);
        int octs = max(1, u_octaves);
        for (int o = 0; o < 8; ++o) {
            if (o >= octs) {
                break;
            }
            val += amp * seamless_simplex(uv, freq, u_seed + float(o) * 23.1);
            norm += amp;
            freq *= u_lacunarity;
            amp *= u_gain;
        }
        val = (val / max(norm, 1.0e-5)) * 0.5 + 0.5;
    }

    val = clamp(val, 0.0, 1.0);
    return vec3(val, val, 1.0);
}

// ---------------------------------------------------------------------------
// Brick Pattern (100% Seamless with Even-Aligned Row Stagger)
// ---------------------------------------------------------------------------
vec3 eval_brick(vec2 uv) {
    float cols = max(1.0, float(u_columns));
    float rows = max(2.0, 2.0 * floor((float(u_rows) + 1.0) * 0.5));

    vec2 st = uv * vec2(cols, rows);
    float row_id = floor(st.y);
    float stagger = mod(row_id, 2.0) * u_row_offset;
    st.x += stagger;

    vec2 cell_id = floor(st);
    vec2 f = fract(st);

    float rand_v = hash21_periodic(cell_id, vec2(cols, rows), u_seed);
    vec2 d_edge = min(f, 1.0 - f);

    // Account for aspect ratio so vertical and horizontal mortar widths match visually
    float aspect = cols / rows;
    float mx = u_mortar_width * 0.5 * aspect;
    float my = u_mortar_width * 0.5;
    float bx = max(1.0e-4, u_bevel * aspect);
    float by = max(1.0e-4, u_bevel);

    float mask_x = smoothstep(mx, mx + bx, d_edge.x);
    float mask_y = smoothstep(my, my + by, d_edge.y);
    float brick_mask = mask_x * mask_y;

    float grain = seamless_simplex(uv, max(cols, rows) * 4.0, u_seed + 91.0) * 0.04;
    float brick_h = mix(0.68, 1.0, mix(0.5, rand_v, u_randomness)) + grain;
    float h = clamp(mix(0.08, brick_h, brick_mask), 0.0, 1.0);

    return vec3(h, rand_v, brick_mask);
}

// ---------------------------------------------------------------------------
// Hexagonal Grid (100% Seamless Equilateral Tileable Lattice)
// ---------------------------------------------------------------------------
float hex_dist(vec2 p) {
    p = abs(p);
    return max(dot(p, normalize(vec2(1.0, 1.7320508))), p.x);
}

vec3 eval_hexagon(vec2 uv) {
    float nx = max(2.0, round(u_scale));
    float ny = max(1.0, round(u_scale / 1.7320508));

    vec2 r = vec2(1.0, 1.7320508);
    vec2 half_r = r * 0.5;
    vec2 p = uv * vec2(nx, ny * r.y);

    vec2 a = mod(p, r) - half_r;
    vec2 b = mod(p - half_r, r) - half_r;

    bool use_a = dot(a, a) < dot(b, b);
    vec2 gv = use_a ? a : b;
    vec2 id = use_a ? floor(p / r) : floor((p - half_r) / r);
    float lattice_tag = use_a ? 3.1 : 17.7;

    float rand_v = hash21_periodic(id, vec2(nx, ny), u_seed + lattice_tag);
    float edge_d = 0.5 - hex_dist(gv);

    float mortar = u_mortar_width * 0.5;
    float bevel = max(0.005, u_bevel);
    float hex_mask = smoothstep(mortar, mortar + bevel, edge_d);

    float grain = seamless_simplex(uv, nx * 3.5, u_seed + 67.0) * 0.035;
    float tile_h = mix(0.65, 1.0, mix(0.5, rand_v, u_randomness)) + grain;
    float h = clamp(mix(0.06, tile_h, hex_mask), 0.0, 1.0);

    return vec3(h, rand_v, hex_mask);
}

void main() {
    float warp_freq = max(2.0, round(u_scale * 0.5));
    vec2 uv = seamless_warp(v_uv, u_distortion, warp_freq, u_seed);

    vec3 res = vec3(0.5);
    if (u_category == 0) {
        res = eval_voronoi(uv);
    } else if (u_category == 1) {
        res = eval_noise(uv);
    } else if (u_category == 2) {
        res = eval_cellular(uv);
    } else if (u_category == 3) {
        res = eval_brick(uv);
    } else {
        res = eval_hexagon(uv);
    }

    frag_color = vec4(res, 1.0);
}
