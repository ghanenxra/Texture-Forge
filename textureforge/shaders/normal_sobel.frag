#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_height;
uniform vec2 u_texel_size;
uniform float u_strength;
uniform float u_res_scale;
uniform int u_invert_y;

void main() {
    float dx = u_texel_size.x;
    float dy = u_texel_size.y;

    float tl = texture(u_height, v_uv + vec2(-dx,  dy)).r;
    float t  = texture(u_height, v_uv + vec2(0.0,  dy)).r;
    float tr = texture(u_height, v_uv + vec2( dx,  dy)).r;
    float l  = texture(u_height, v_uv + vec2(-dx, 0.0)).r;
    float r  = texture(u_height, v_uv + vec2( dx, 0.0)).r;
    float bl = texture(u_height, v_uv + vec2(-dx, -dy)).r;
    float b  = texture(u_height, v_uv + vec2(0.0, -dy)).r;
    float br = texture(u_height, v_uv + vec2( dx, -dy)).r;

    // 3x3 Sobel gradients in OpenGL UV space (+X right, +Y up)
    float dX = (tr + 2.0 * r + br) - (tl + 2.0 * l + bl);
    float dY = (tl + 2.0 * t + tr) - (bl + 2.0 * b + br);

    float s = u_strength * max(0.25, u_res_scale);
    float nx = -dX * s;
    float ny = -dY * s;
    if (u_invert_y == 1) {
        ny = -ny; // DirectX (-Y) convention
    }

    vec3 n = normalize(vec3(nx, ny, 1.0));
    frag_color = vec4(n * 0.5 + 0.5, 1.0);
}
