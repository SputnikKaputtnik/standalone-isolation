#version 450
// A frame at her chest that faces the eyes, and the sparks on their way there: slivers from tail to tip. src/render/landing.cpp.
#ifdef MULTIVIEW
#extension GL_EXT_multiview : require
#endif
layout(set = 1, binding = 0) uniform Views { mat4 view_proj[2]; };
layout(set = 1, binding = 1) uniform Stash { vec4 eye, spot, tip[24], tail[24]; }; // (LevelRenderer::Stash)
layout(location = 0) out vec2 v_at;      // the frame: metres from its middle; a spark: 0 at the tail to 1 at the tip, and -1..1 across
layout(location = 1) flat out vec2 v_is; // how bright; 1: the frame
layout(location = 2) out float v_depth;
layout(location = 3) flat out int v_view;

void main() {
#ifdef MULTIVIEW
    const int view = int(gl_ViewIndex);
#else
    const int view = 0;
#endif
    const int i = gl_VertexIndex / 6 - 1;
    const vec2 corner = vec2[6](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1))[gl_VertexIndex % 6];
    vec3 p;
    if (i < 0) {
        const vec3 to = normalize(eye.xyz - spot.xyz), x = normalize(cross(abs(to.y) > 0.99 ? vec3(1, 0, 0) : vec3(0, 1, 0), to)), y = cross(to, x);
        v_at = corner * 0.075, v_is = vec2(spot.w, 1.0);
        p = spot.xyz + x * v_at.x + y * v_at.y;
    } else {
        const vec3 along = tip[i].xyz - tail[i].xyz + vec3(0, 1e-5, 0), to = eye.xyz - tip[i].xyz;
        const vec3 across = normalize(cross(along, to) + vec3(1e-7, 0, 0)), ahead = normalize(along);
        const float least = max(0.016 - length(along), 0.0); // (never a dot)
        v_at = vec2(corner.x * 0.5 + 0.5, corner.y), v_is = vec2(tip[i].w, 0.0);
        p = mix(tail[i].xyz - ahead * least, tip[i].xyz, v_at.x) + across * (corner.y * 0.0011);
    }
    gl_Position = i < 0 || tip[i].w > 0.0 ? view_proj[view] * vec4(p, 1.0) : vec4(0, 0, -1, 1);
    v_depth = gl_Position.z, v_view = view;
}
