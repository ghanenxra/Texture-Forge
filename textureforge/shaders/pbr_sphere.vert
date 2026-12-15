#version 330 core

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec3 in_tangent;

uniform mat4 u_mvp;
uniform mat4 u_model;
uniform sampler2D u_height;
uniform float u_disp_strength;

out vec3 v_world_pos;
out vec3 v_normal;
out vec3 v_tangent;
out vec3 v_bitangent;
out vec2 v_uv;

void main() {
    float h = texture(u_height, in_uv).r;
    vec3 displaced = in_pos + in_normal * ((h - 0.5) * u_disp_strength);

    vec4 world = u_model * vec4(displaced, 1.0);
    v_world_pos = world.xyz;

    mat3 nmat = mat3(u_model);
    v_normal = normalize(nmat * in_normal);
    v_tangent = normalize(nmat * in_tangent);
    v_bitangent = normalize(cross(v_normal, v_tangent));
    v_uv = in_uv;

    gl_Position = u_mvp * vec4(displaced, 1.0);
}
