#version 450
// Where a step off a ladder leads: a ring on the floor and lines from it up towards the ceiling. src/render/landing.cpp.
#ifdef MULTIVIEW
#extension GL_EXT_multiview : require
#endif
layout(set = 1, binding = 0) uniform Views { mat4 view_proj[2]; };
layout(set = 1, binding = 1) uniform Place { vec4 at, size; }; // at: the floor's middle; how much is seen; size: how far out the ring is, how high the lines go, 1: the target encodes sRGB itself
layout(location = 0) out vec3 v_at;    // from the middle, metres; of the lines: round it (0..1), and how far up (0..1)
layout(location = 1) flat out float v_up; // 1: the lines
layout(location = 2) out float v_depth;
layout(location = 3) flat out int v_view;
const int ROUND = 48;

void main() {
#ifdef MULTIVIEW
    const int view = int(gl_ViewIndex);
#else
    const int view = 0;
#endif
    const vec2 corner = vec2[6](vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 0), vec2(1, 1), vec2(0, 1))[gl_VertexIndex % 6];
    vec3 p;
    if (gl_VertexIndex < 6) {
        const vec2 flat_ = (corner * 2.0 - 1.0) * size.x * 1.35;
        p = vec3(flat_.x, 0.012, flat_.y), v_at = vec3(flat_, 0.0), v_up = 0.0;
    } else {
        const float round_ = (float(gl_VertexIndex / 6 - 1) + corner.x) / float(ROUND), a = round_ * 6.2831853;
        p = vec3(cos(a) * size.x, 0.012 + corner.y * size.y, sin(a) * size.x), v_at = vec3(round_, corner.y, 0.0), v_up = 1.0;
    }
    gl_Position = view_proj[view] * vec4(at.xyz + p, 1.0);
    v_depth = gl_Position.z, v_view = view;
}
