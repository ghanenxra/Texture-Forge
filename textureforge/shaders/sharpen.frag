#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_source;
uniform vec2 u_texel_size;
uniform float u_amount;

void main() {
    vec4 center = texture(u_source, v_uv);
    if (u_amount <= 0.001) {
        frag_color = center;
        return;
    }

    vec2 dx = vec2(u_texel_size.x, 0.0);
    vec2 dy = vec2(0.0, u_texel_size.y);

    float blur =
        texture(u_source, v_uv - dx - dy).r * 0.0625 +
        texture(u_source, v_uv      - dy).r * 0.125  +
        texture(u_source, v_uv + dx - dy).r * 0.0625 +
        texture(u_source, v_uv - dx     ).r * 0.125  +
        center.r                            * 0.25   +
        texture(u_source, v_uv + dx     ).r * 0.125  +
        texture(u_source, v_uv - dx + dy).r * 0.0625 +
        texture(u_source, v_uv      + dy).r * 0.125  +
        texture(u_source, v_uv + dx + dy).r * 0.0625;

    float sharpened = clamp(center.r + u_amount * (center.r - blur), 0.0, 1.0);
    frag_color = vec4(sharpened, sharpened, sharpened, 1.0);
}
