#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_source;
uniform int u_use_red_only;
uniform int u_invert;
uniform float u_contrast;
uniform float u_brightness;

void main() {
    vec3 col = texture(u_source, v_uv).rgb;
    float h = (u_use_red_only == 1)
        ? col.r
        : dot(col, vec3(0.2126, 0.7152, 0.0722));

    if (u_invert == 1) {
        h = 1.0 - h;
    }

    h = (h - 0.5) * u_contrast + 0.5 + u_brightness;
    h = clamp(h, 0.0, 1.0);

    frag_color = vec4(h, h, h, 1.0);
}
