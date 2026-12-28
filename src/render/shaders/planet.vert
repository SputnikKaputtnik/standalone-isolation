#version 450
// A planet, its glow or its sun (CA_PLANET): infinitely far, the way it lies from the middle of the world. src/render/planet.cpp.
#ifdef MULTIVIEW
#extension GL_EXT_multiview : require
#endif
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec3 a_tangent;
layout(location = 3) in vec2 a_uv;
layout(set = 1, binding = 0) uniform Views { mat4 view_proj[2]; };
layout(set = 1, binding = 1) uniform Planet {
    vec4 row[3];   // its place
    vec4 from;     // the middle of the world, as it has it; its size
};
layout(location = 0) out vec3 v_normal;
layout(location = 1) out vec3 v_to_eye;
layout(location = 2) out vec2 v_uv;

void main() {
#ifdef MULTIVIEW
    const int view = int(gl_ViewIndex);
#else
    const int view = 0;
#endif
    const vec3 middle = vec3(row[0].w, row[1].w, row[2].w);
    const vec3 at = vec3(dot(row[0].xyz, a_pos), dot(row[1].xyz, a_pos), dot(row[2].xyz, a_pos)) * from.w + middle - from.xyz;
    v_normal = vec3(dot(row[0].xyz, a_normal), dot(row[1].xyz, a_normal), dot(row[2].xyz, a_normal));
    v_to_eye = -at;
    v_uv = a_uv;
    gl_Position = view_proj[view] * vec4(at, 0.0);
    gl_Position.z = 0.0; // (behind all there is)
}
