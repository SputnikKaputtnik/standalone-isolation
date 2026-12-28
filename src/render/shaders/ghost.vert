#version 450
// A hand's silhouette: her own hands' mesh, bent by bones of its own. src/render/landing.cpp.
#ifdef MULTIVIEW
#extension GL_EXT_multiview : require
#endif
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec4 a_normal;
layout(location = 2) in uvec4 a_bones;
layout(location = 3) in vec4 a_weights;
layout(std430, set = 0, binding = 0) readonly buffer Bones { vec4 bones[]; };
layout(set = 1, binding = 0) uniform Views { mat4 view_proj[2]; };
layout(set = 1, binding = 1) uniform Ghost { vec4 at[2], eye[2], first, ahead[2]; }; // at: each hand's middle, how much of it is seen; ahead: the way its knuckles are; first: their first bone
layout(location = 0) out vec3 v_normal;
layout(location = 1) out vec3 v_to_eye;
layout(location = 2) out float v_much;
layout(location = 3) out float v_depth;
layout(location = 4) flat out int v_view;

void main() {
#ifdef MULTIVIEW
    const int view = int(gl_ViewIndex);
#else
    const int view = 0;
#endif
    const uvec4 from = (uvec4(uint(first.x)) + a_bones) * 3u;
    vec4 row[3];
    for (uint r = 0u; r < 3u; ++r) row[r] = bones[from.x + r] * a_weights.x + bones[from.y + r] * a_weights.y + bones[from.z + r] * a_weights.z + bones[from.w + r] * a_weights.w;
    const vec4 p = vec4(a_pos, 1.0);
    const vec3 is = vec3(dot(row[0], p), dot(row[1], p), dot(row[2], p));
    v_normal = vec3(dot(row[0].xyz, a_normal.xyz), dot(row[1].xyz, a_normal.xyz), dot(row[2].xyz, a_normal.xyz));
    v_to_eye = eye[view].xyz - is;
    const vec3 a = is - at[0].xyz, b = is - at[1].xyz;
    // (The hand alone: her wrist, and what is on it, fade.)
    const bool left = at[0].w > 0.0 && (at[1].w <= 0.0 || dot(a, a) < dot(b, b)); // (whose it is: one that is not shown has no place)
    // (How far from the middle, of what is not ahead of it: over an edge the wrist is below the hand, not behind it.)
    const vec3 off = left ? a : b;
    v_much = (left ? at[0].w : at[1].w) * (1.0 - smoothstep(0.07, 0.095, length(off)) * smoothstep(0.0, 0.025, -dot(off, left ? ahead[0].xyz : ahead[1].xyz)));
    gl_Position = view_proj[view] * vec4(is, 1.0);
    v_depth = gl_Position.z, v_view = view;
}
