#version 450
// The glass of a helmet that is worn, lit at its corners: src/render/visor.cpp.
#ifdef MULTIVIEW
#extension GL_EXT_multiview : require
#endif
#extension GL_GOOGLE_include_directive : require
#include "visor.glsl"
layout(location = 0) in vec3 a_at;
layout(location = 1) in vec4 a_uv; // z, w: how much of the drops and of the dirt there is
layout(set = 1, binding = 1) uniform Views { mat4 view_proj[2]; };
VISOR(set = 1);
#include "light_by.glsl"
layout(location = 0) out vec3 v_light;
layout(location = 1) out vec4 v_uv;
layout(location = 2) out float v_depth; // clip space's: times 1 / w it is the depth
layout(location = 3) flat out int v_view;

void main() {
#ifdef MULTIVIEW
    const int view = int(gl_ViewIndex);
#else
    const int view = 0;
#endif
    const vec3 at = a_at * mat3(row0.xyz, row1.xyz, row2.xyz) + vec3(row0.w, row1.w, row2.w);
    gl_Position = view_proj[view] * vec4(at, 1.0);
    v_depth = gl_Position.z, v_view = view, v_uv = a_uv;
    v_light = light_at(at) + light_around(around);
    // (Under a lamp near by the original's camera takes the whole picture down. Ours stays as it is, and there the frost went white: strong light counts for less on the glass.)
    v_light /= 1.0 + 0.5 * dot(v_light, vec3(0.299, 0.587, 0.114));
}
