#version 450
// Green as the game's terminals, and seen through. OVER: onto a finished picture, so what hides it is asked here; else into the particles' small one, which holds light.
#extension GL_GOOGLE_include_directive : require
precision highp float;
layout(location = 0) in vec3 v_at;
layout(location = 1) flat in float v_up;
layout(location = 2) in float v_depth;
layout(location = 3) flat in int v_view;
layout(location = 0) out vec4 o_color;
layout(set = 2, binding = 0) uniform highp sampler2DArray u_color; // the frame; alpha: its depth
layout(set = 3, binding = 0) uniform Place { vec4 at, size; };
layout(set = 3, binding = 1) uniform Frame { vec4 drawn, one; }; // (visor.frag's)
#ifndef OVER
#include "curve.glsl"
#endif
const vec3 GREEN = vec3(0.30, 1.0, 0.46);
const float LINES = 24.0;

void main() {
#ifdef OVER
    if (v_depth * gl_FragCoord.w < textureLod(u_color, vec3(drawn.xy + gl_FragCoord.xy * one.xy * drawn.zw, float(v_view)), 0.0).a) discard;
#endif
    float bright, hides;
    if (v_up > 0.5) {
        // (A line is 9 mm wide, but never thinner than what is drawn: it would flicker.)
        const float round_ = 6.2831853 * size.x, off = abs(fract(v_at.x * LINES) - 0.5) / LINES * round_, dot_ = max(fwidth(v_at.x) * round_, 1e-4);
        const float half_ = max(0.0045, 0.7 * dot_), line = (1.0 - smoothstep(half_ * 0.4, half_ * 1.4, off)) * 0.0045 / half_;
        const float left = 1.0 - v_at.y;
        bright = (0.75 * line + 0.035) * left * left, hides = 0.25 * bright;
    } else {
        const float out_ = length(v_at.xy), dot_ = max(fwidth(out_), 1e-4), wide = max(0.011, 0.8 * dot_);
        const float ring = 1.0 - smoothstep(wide * 0.5, wide * 1.5, abs(out_ - size.x)), inner = 1.0 - smoothstep(wide * 0.3, wide, abs(out_ - size.x * 0.82));
        const float within = 1.0 - smoothstep(size.x - dot_, size.x + dot_, out_), halo = exp(-max(out_ - size.x, 0.0) * 22.0) * (1.0 - smoothstep(size.x * 1.15, size.x * 1.33, out_));
        bright = ring * 0.95 + inner * 0.35 + within * 0.16 + (1.0 - within) * halo * 0.22, hides = within * 0.22 + ring * 0.5;
    }
    vec3 color = mix(GREEN, vec3(0.85, 1.0, 0.9), clamp(bright - 0.75, 0.0, 1.0) * 0.6) * bright;
#ifndef OVER
    const float y = max(dot(color, BRIGHT), 1e-5);
    color *= light_of(min(y, 0.94)) / y; // (as light, so that it is as bright as this once the picture is toned)
#endif
    if (size.z < 0.5) color = pow(color, vec3(1.0 / 2.2));
    o_color = vec4(color, hides) * at.w;
}
