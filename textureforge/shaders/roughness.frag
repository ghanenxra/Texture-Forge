#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_source;
uniform int u_invert;
uniform float u_brightness;
uniform float u_contrast;
uniform float u_level_min;
uniform float u_level_max;
uniform float u_gamma;

void main() {
    vec3 col = texture(u_source, v_uv).rgb;
    float val = dot(col, vec3(0.2126, 0.7152, 0.0722));

    if (u_invert == 1) {
        val = 1.0 - val;
    }

    val = (val - 0.5) * u_contrast + 0.5 + u_brightness;
    float span = max(1.0e-4, u_level_max - u_level_min);
    val = clamp((val - u_level_min) / span, 0.0, 1.0);
    val = pow(val, 1.0 / max(0.05, u_gamma));
    val = clamp(val, 0.0, 1.0);

    frag_color = vec4(val, val, val, 1.0);
}
