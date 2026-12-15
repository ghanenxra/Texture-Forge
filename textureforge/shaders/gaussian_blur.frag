#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_source;
uniform vec2 u_direction;
uniform float u_radius;

void main() {
    if (u_radius <= 0.05) {
        frag_color = texture(u_source, v_uv);
        return;
    }

    float half_span = max(1.0, u_radius * 2.0);
    float stride = max(1.0, half_span / 24.0);
    int taps = int(min(24.0, ceil(half_span / stride)));
    float sigma = max(0.5, u_radius * 0.65);

    vec4 accum = vec4(0.0);
    float weight_sum = 0.0;

    for (int i = -24; i <= 24; ++i) {
        if (abs(i) > taps) {
            continue;
        }
        float offset = float(i) * stride;
        float w = exp(-(offset * offset) / (2.0 * sigma * sigma));
        accum += texture(u_source, v_uv + u_direction * offset) * w;
        weight_sum += w;
    }

    frag_color = accum / max(weight_sum, 1e-6);
}
