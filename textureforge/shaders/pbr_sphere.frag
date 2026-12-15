#version 330 core

in vec3 v_world_pos;
in vec3 v_normal;
in vec3 v_tangent;
in vec3 v_bitangent;
in vec2 v_uv;

out vec4 frag_color;

uniform sampler2D u_albedo;
uniform sampler2D u_normal;
uniform sampler2D u_roughness;
uniform sampler2D u_ao;

uniform vec3 u_camera_pos;
uniform vec3 u_light_dir;
uniform float u_metallic;
uniform int u_invert_y;

const float PI = 3.14159265359;

float distribution_ggx(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float ndoth = max(dot(N, H), 0.0);
    float ndoth2 = ndoth * ndoth;
    float denom = ndoth2 * (a2 - 1.0) + 1.0;
    return a2 / max(PI * denom * denom, 1.0e-5);
}

float geometry_schlick_ggx(float ndotv, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return ndotv / max(ndotv * (1.0 - k) + k, 1.0e-5);
}

float geometry_smith(vec3 N, vec3 V, vec3 L, float roughness) {
    return geometry_schlick_ggx(max(dot(N, V), 0.0), roughness) *
           geometry_schlick_ggx(max(dot(N, L), 0.0), roughness);
}

vec3 fresnel_schlick(float cos_theta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cos_theta, 0.0, 1.0), 5.0);
}

vec3 fresnel_schlick_roughness(float cos_theta, vec3 F0, float roughness) {
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cos_theta, 0.0, 1.0), 5.0);
}

vec3 studio_ibl(vec3 R, float roughness) {
    float y = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 ground = vec3(0.08, 0.09, 0.11);
    vec3 horizon = vec3(0.32, 0.38, 0.48);
    vec3 sky = vec3(0.75, 0.85, 1.00);
    vec3 env = mix(ground, horizon, smoothstep(0.15, 0.50, y));
    env = mix(env, sky, smoothstep(0.50, 0.92, y));

    // Soft studio overhead softbox highlight
    float softbox = smoothstep(0.65, 0.98, R.y) * smoothstep(-0.6, 0.6, R.x);
    env += vec3(0.9, 0.92, 0.95) * softbox * (1.0 - roughness * 0.85);
    return mix(env, vec3(0.28, 0.31, 0.36), roughness * 0.72);
}

vec3 aces_filmic(vec3 x) {
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec4 albedo_tex = texture(u_albedo, v_uv);
    vec3 albedo = pow(albedo_tex.rgb, vec3(2.2));
    float roughness = clamp(texture(u_roughness, v_uv).r, 0.045, 1.0);
    float ao = clamp(texture(u_ao, v_uv).r, 0.0, 1.0);

    vec3 n_tan = texture(u_normal, v_uv).xyz * 2.0 - 1.0;
    if (u_invert_y == 1) {
        n_tan.y = -n_tan.y;
    }
    mat3 TBN = mat3(normalize(v_tangent), normalize(v_bitangent), normalize(v_normal));
    vec3 N = normalize(TBN * n_tan);
    vec3 V = normalize(u_camera_pos - v_world_pos);

    vec3 F0 = mix(vec3(0.04), albedo, u_metallic);

    // Key directional studio light + cool rim light
    vec3 light_dirs[2];
    vec3 light_cols[2];
    light_dirs[0] = normalize(u_light_dir);
    light_cols[0] = vec3(2.6, 2.52, 2.40);
    light_dirs[1] = normalize(vec3(-u_light_dir.x * 0.8, 0.35, -u_light_dir.z * 0.8));
    light_cols[1] = vec3(0.55, 0.72, 0.95);

    vec3 Lo = vec3(0.0);
    for (int i = 0; i < 2; ++i) {
        vec3 L = light_dirs[i];
        vec3 H = normalize(V + L);
        float ndotl = max(dot(N, L), 0.0);
        if (ndotl > 0.0) {
            float NDF = distribution_ggx(N, H, roughness);
            float G = geometry_smith(N, V, L, roughness);
            vec3 F = fresnel_schlick(max(dot(H, V), 0.0), F0);

            vec3 kS = F;
            vec3 kD = (vec3(1.0) - kS) * (1.0 - u_metallic);

            vec3 spec = (NDF * G * F) / max(4.0 * max(dot(N, V), 0.0) * ndotl, 1.0e-4);
            Lo += (kD * albedo / PI + spec) * light_cols[i] * ndotl;
        }
    }

    // Ambient studio IBL contribution modulated by AO
    vec3 R = reflect(-V, N);
    vec3 F_env = fresnel_schlick_roughness(max(dot(N, V), 0.0), F0, roughness);
    vec3 kD_env = (1.0 - F_env) * (1.0 - u_metallic);
    vec3 irradiance = mix(vec3(0.14, 0.16, 0.19), vec3(0.38, 0.42, 0.48), N.y * 0.5 + 0.5);
    vec3 diffuse_env = irradiance * albedo * kD_env;
    vec3 spec_env = studio_ibl(R, roughness) * F_env * (1.0 - roughness * 0.45);
    vec3 ambient = (diffuse_env + spec_env) * ao;

    vec3 color = ambient + Lo;
    color = aces_filmic(color);
    color = pow(color, vec3(1.0 / 2.2));

    frag_color = vec4(color, 1.0);
}
