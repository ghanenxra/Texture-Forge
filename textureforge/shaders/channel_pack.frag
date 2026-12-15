#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_albedo;
uniform sampler2D u_normal;
uniform sampler2D u_roughness;
uniform sampler2D u_height;
uniform sampler2D u_ao;

uniform sampler2D u_custom_r;
uniform sampler2D u_custom_g;
uniform sampler2D u_custom_b;
uniform sampler2D u_custom_a;

// Source enum codes:
// 0=AO, 1=Roughness, 2=Height, 3=AlbedoLum, 4=AlbedoR, 5=AlbedoG, 6=AlbedoB,
// 7=NormalX, 8=NormalY, 9=NormalZ, 10=Constant, 11=CustomImage
uniform int u_source[4];
uniform float u_constant[4];
uniform int u_invert[4];
// Subchannel for CustomImage: 0=Lum, 1=R, 2=G, 3=B, 4=A
uniform int u_subchannel[4];

float extract_sub(vec4 tex, int sub) {
    if (sub == 1) return tex.r;
    if (sub == 2) return tex.g;
    if (sub == 3) return tex.b;
    if (sub == 4) return tex.a;
    return dot(tex.rgb, vec3(0.2126, 0.7152, 0.0722));
}

float eval_slot(int slot, int src, float cval, int inv, int sub) {
    float v = cval;

    if (src == 0) {
        v = texture(u_ao, v_uv).r;
    } else if (src == 1) {
        v = texture(u_roughness, v_uv).r;
    } else if (src == 2) {
        v = texture(u_height, v_uv).r;
    } else if (src == 3) {
        vec3 a = texture(u_albedo, v_uv).rgb;
        v = dot(a, vec3(0.2126, 0.7152, 0.0722));
    } else if (src == 4) {
        v = texture(u_albedo, v_uv).r;
    } else if (src == 5) {
        v = texture(u_albedo, v_uv).g;
    } else if (src == 6) {
        v = texture(u_albedo, v_uv).b;
    } else if (src == 7) {
        v = texture(u_normal, v_uv).r;
    } else if (src == 8) {
        v = texture(u_normal, v_uv).g;
    } else if (src == 9) {
        v = texture(u_normal, v_uv).b;
    } else if (src == 10) {
        v = cval;
    } else if (src == 11) {
        vec4 ctex = vec4(0.0);
        if (slot == 0) ctex = texture(u_custom_r, v_uv);
        else if (slot == 1) ctex = texture(u_custom_g, v_uv);
        else if (slot == 2) ctex = texture(u_custom_b, v_uv);
        else ctex = texture(u_custom_a, v_uv);
        v = extract_sub(ctex, sub);
    }

    if (inv == 1) {
        v = 1.0 - v;
    }
    return clamp(v, 0.0, 1.0);
}

void main() {
    float r = eval_slot(0, u_source[0], u_constant[0], u_invert[0], u_subchannel[0]);
    float g = eval_slot(1, u_source[1], u_constant[1], u_invert[1], u_subchannel[1]);
    float b = eval_slot(2, u_source[2], u_constant[2], u_invert[2], u_subchannel[2]);
    float a = eval_slot(3, u_source[3], u_constant[3], u_invert[3], u_subchannel[3]);
    frag_color = vec4(r, g, b, a);
}
