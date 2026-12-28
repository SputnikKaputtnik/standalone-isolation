#version 450
// A lamp's light in the air (CA_VOLUME_LIGHT): the pyramid that holds its beam. src/render/haze.cpp.
#ifdef MULTIVIEW
#extension GL_EXT_multiview : require
#endif
#extension GL_GOOGLE_include_directive : require
#include "haze.glsl"
#include "beam.glsl"
layout(set = 0, binding = 0) uniform mediump sampler3D t_grade;
layout(set = 1, binding = 0) uniform Beams { Beam beams[MOST]; };
VIEWS;
#define TONE highp
#include "tone.glsl"
#include "as_light.glsl"
layout(location = 0) out vec3 v_ray; // from the eye
layout(location = 1) flat out vec3 v_from; // the eye from the lamp
layout(location = 2) flat out vec3 v_light;
layout(location = 3) flat out int v_which;
layout(location = 4) flat out int v_view;

void main() {
#ifdef MULTIVIEW
    const int view = int(gl_ViewIndex);
#else
    const int view = 0;
#endif
    const Beam b = beams[gl_InstanceIndex];
    const vec3 across = b.across.xyz / dot(b.across.xyz, b.across.xyz), up = b.up.xyz / dot(b.up.xyz, b.up.xyz);
    const vec2 corners[4] = {vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0)};
    const int corner = gl_VertexIndex % 3, face = gl_VertexIndex / 3; // four sides, then the end
    vec3 at = vec3(0.0);
    if (face < 4 ? corner > 0 : true) {
        const int of[6] = {0, 2, 1, 0, 3, 2};
        vec2 c = corners[face < 4 ? (face + corner - 1) & 3 : of[gl_VertexIndex - 12]];
        c.x *= sign(dot(cross(across, up), b.way.xyz)); // (its sides seen from outside the same way round)
        at = (b.way.xyz + across * c.x + up * c.y) * b.place.w;
    }
    at += b.place.xyz;
    gl_Position = view_proj[view] * vec4(at, 1.0);
    gl_Position.z = 0.9999 * gl_Position.w; // (as fog.vert)
    v_ray = at - eyes[view].xyz, v_from = eyes[view].xyz - b.place.xyz, v_which = gl_InstanceIndex, v_view = view;
    v_light = as_light(b.light.rgb * eyes[0].w);
}
