#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_after_tex;
uniform sampler2D u_before_tex;

uniform vec2 u_viewport_size;
uniform float u_zoom;
uniform vec2 u_pan;
uniform int u_tile_repeat;
uniform int u_split_enabled;
uniform float u_split_pos;
uniform int u_isolate_channel;  // -1=RGBA, 0=R, 1=G, 2=B, 3=A
uniform int u_alpha_only;       // 1=visualize alpha as grayscale

vec3 checkerboard(vec2 px) {
    vec2 cell = floor(px / 12.0);
    float checker = mod(cell.x + cell.y, 2.0);
    return mix(vec3(0.14, 0.16, 0.19), vec3(0.20, 0.23, 0.27), checker);
}

void main() {
    vec2 aspect = vec2(u_viewport_size.x / max(1.0, u_viewport_size.y), 1.0);
    // Fit square texture neatly with 90% viewport padding at zoom=1.0
    vec2 centered = (v_uv - 0.5) * aspect / 0.88;
    vec2 tex_uv = (centered - u_pan) / max(0.05, u_zoom) + 0.5;

    float rep = float(max(1, u_tile_repeat));
    vec2 tiled_uv = (tex_uv - 0.5) * rep + 0.5;

    bool inside = (tiled_uv.x >= 0.0 && tiled_uv.x <= rep && tiled_uv.y >= 0.0 && tiled_uv.y <= rep);
    if (!inside) {
        // Subtle canvas grid backdrop outside texture bounds
        vec2 px = v_uv * u_viewport_size;
        vec3 bg = vec3(0.055, 0.065, 0.082);
        frag_color = vec4(bg, 1.0);
        return;
    }

    vec2 sample_uv = fract(tiled_uv);
    bool is_left = (u_split_enabled == 1) && (v_uv.x < u_split_pos);
    vec4 tex = is_left ? texture(u_before_tex, sample_uv) : texture(u_after_tex, sample_uv);

    vec3 out_rgb;
    if (u_alpha_only == 1) {
        out_rgb = vec3(tex.a);
    } else if (u_isolate_channel == 0) {
        out_rgb = vec3(tex.r);
    } else if (u_isolate_channel == 1) {
        out_rgb = vec3(tex.g);
    } else if (u_isolate_channel == 2) {
        out_rgb = vec3(tex.b);
    } else if (u_isolate_channel == 3) {
        out_rgb = vec3(tex.a);
    } else {
        vec3 bg = checkerboard(v_uv * u_viewport_size);
        out_rgb = mix(bg, tex.rgb, tex.a);
    }

    // Crisp 1px border around each tile frame when tiled or single
    vec2 edge_px = abs(tiled_uv - round(tiled_uv)) * u_viewport_size.y * 0.88 * u_zoom / rep;
    if (edge_px.x < 1.0 || edge_px.y < 1.0) {
        out_rgb = mix(out_rgb, vec3(0.22, 0.27, 0.34), 0.65);
    }

    // Split-screen vertical divider line
    if (u_split_enabled == 1) {
        float dist_px = abs(v_uv.x - u_split_pos) * u_viewport_size.x;
        if (dist_px < 1.5) {
            out_rgb = vec3(0.22, 0.74, 0.97);
        }
    }

    frag_color = vec4(out_rgb, 1.0);
}
