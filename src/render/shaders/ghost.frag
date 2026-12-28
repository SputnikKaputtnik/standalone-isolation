#version 450
// Blue, as all that a hand can take: a clear outline, and little within it. OVER: as landing.frag has it.
#extension GL_GOOGLE_include_directive : require
precision highp float;
layout(location = 0) in vec3 v_normal;
layout(location = 1) in vec3 v_to_eye;
layout(location = 2) in float v_much;
layout(location = 3) in float v_depth;
layout(location = 4) flat in int v_view;
layout(location = 0) out vec4 o_color;
layout(set = 2, binding = 0) uniform highp sampler2DArray u_color; // the frame; alpha: its depth
layout(set = 3, binding = 0) uniform Look { vec4 look; };          // x: how bright now; y: 1: the target encodes sRGB itself
layout(set = 3, binding = 1) uniform Frame { vec4 drawn, one; };   // (visor.frag's)
#ifndef OVER
#include "curve.glsl"
#endif
const vec3 BLUE = vec3(0.05, 0.36, 1.0);

void main() {
#ifdef OVER
    // (It lies on what it is shown on: a little of it may be in there.)
    if (v_depth * gl_FragCoord.w * 1.02 < textureLod(u_color, vec3(drawn.xy + gl_FragCoord.xy * one.xy * drawn.zw, float(v_view)), 0.0).a) discard;
#endif
    const float facing = clamp(dot(normalize(v_normal), normalize(v_to_eye)), 0.0, 1.0);
    const float rim = smoothstep(0.42, 0.78, 1.0 - facing);
    if (v_much < 0.004) discard;
    const float bright = (0.30 + 0.70 * rim) * look.x;
    vec3 color = mix(BLUE, vec3(0.45, 0.75, 1.0), rim * 0.4) * bright;
#ifndef OVER
    const float y = max(dot(color, BRIGHT), 1e-5);
    color *= light_of(min(y, 0.94)) / y;
#endif
    if (look.y < 0.5) color = pow(color, vec3(1.0 / 2.2));
    o_color = vec4(color, 0.45 + 0.25 * rim) * v_much;
}
