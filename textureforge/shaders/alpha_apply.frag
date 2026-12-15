#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_base;
uniform sampler2D u_mask;
uniform int u_mode;         // 0=Solid, 1=Luminance Threshold, 2=Mask Image
uniform float u_solid_opacity;
uniform float u_threshold;
uniform float u_softness;
uniform int u_invert;

void main() {
    vec4 base = texture(u_base, v_uv);
    float alpha = base.a;

    if (u_mode == 0) {
        alpha = clamp(u_solid_opacity, 0.0, 1.0);
    } else if (u_mode == 1) {
        float lum = dot(base.rgb, vec3(0.2126, 0.7152, 0.0722));
        float edge = max(0.001, u_softness * 0.5);
        alpha = smoothstep(u_threshold - edge, u_threshold + edge, lum);
    } else {
        vec4 m = texture(u_mask, v_uv);
        alpha = dot(m.rgb, vec3(0.2126, 0.7152, 0.0722));
    }

    if (u_invert == 1) {
        alpha = 1.0 - alpha;
    }

    frag_color = vec4(base.rgb, clamp(alpha, 0.0, 1.0));
}
