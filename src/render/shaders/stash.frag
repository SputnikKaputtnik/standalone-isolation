#version 450
// Violet as what goes into her pockets. OVER: as landing.frag's.
#extension GL_GOOGLE_include_directive : require
precision highp float;
layout(location = 0) in vec2 v_at;
layout(location = 1) flat in vec2 v_is;
layout(location = 2) in float v_depth;
layout(location = 3) flat in int v_view;
layout(location = 0) out vec4 o_color;
layout(set = 2, binding = 0) uniform highp sampler2DArray u_color; // the frame; alpha: its depth
layout(set = 3, binding = 0) uniform Look { vec4 look; }; // how much is seen; 1: the target encodes sRGB itself
layout(set = 3, binding = 1) uniform Frame { vec4 drawn, one; }; // (visor.frag's)
#ifndef OVER
#include "curve.glsl"
#endif
const vec3 VIOLET = vec3(0.50, 0.12, 1.0);

void main() {
#ifdef OVER
    if (v_depth * gl_FragCoord.w < textureLod(u_color, vec3(drawn.xy + gl_FragCoord.xy * one.xy * drawn.zw, float(v_view)), 0.0).a) discard;
#endif
    float bright, white;
    if (v_is.y > 0.5) { // a square with its corners cut off, open in the middle of each side; it closes in as it gets brighter
        const vec2 p = abs(v_at) / mix(1.16, 0.92, clamp(v_is.x, 0.0, 1.0));
        const float cut = max(max(p.x, p.y), (p.x + p.y) * 0.7071 * 0.93), dot_ = max(fwidth(cut), 1e-5);
        const float line = 1.0 - smoothstep(0.0013, 0.0013 + dot_, abs(cut - 0.052)), corners = smoothstep(0.018, 0.018 + dot_, min(p.x, p.y));
        const float diamond = p.x + p.y, heart = 1.0 - smoothstep(0.0075, 0.0075 + dot_, diamond), within = 1.0 - smoothstep(0.052, 0.052 + dot_, cut);
        bright = (line * corners * 0.95 + heart * 0.7 + within * 0.012) * v_is.x, white = (line * corners + heart) * 0.25 * v_is.x;
    } else { // widest near the tip, and to a point at either end
        const float half_ = v_at.x > 0.8 ? (1.0 - v_at.x) / 0.2 : v_at.x / 0.8, dot_ = max(fwidth(v_at.y), 1e-4);
        const float is = 1.0 - smoothstep(half_ - dot_ * 0.5, half_ + dot_ * 0.5, abs(v_at.y));
        bright = is * v_is.x * (0.35 + 0.65 * v_at.x), white = is * smoothstep(0.45, 0.9, v_at.x) * 0.85;
    }
    vec3 color = mix(VIOLET, vec3(0.95, 0.88, 1.0), white) * bright;
#ifndef OVER
    const float y = max(dot(color, BRIGHT), 1e-5);
    color *= light_of(min(y, 0.94)) / y;
#endif
    if (look.y < 0.5) color = pow(color, vec3(1.0 / 2.2));
    o_color = vec4(color, 0.25 * bright) * look.x;
}
