#version 450
// Particles drawn smaller than what is shown (LevelRenderer::draw_over). DEPTH: first the frame's depths into that picture's own, so
// that what is hidden is never shaded; else the picture, added to a sharpened one (temporal.frag adds it by itself).
#extension GL_GOOGLE_include_directive : require
layout(location = 0) flat in int v_layer;
layout(set = 3, binding = 0) uniform Where { vec4 drawn, one; }; // DEPTH: where in the frame it was drawn: top left, size; one over this picture's size. Else the part of the picture that is used; one over the target's; z: 1 if that encodes sRGB itself
#if defined(DEPTH) || defined(DEPTHS)
layout(set = 2, binding = 0) uniform highp sampler2DArray u_color; // the frame; alpha: its depth
#ifdef DEPTHS
// The frame's depths alone, as small as that picture (TemporalOptions::small_depths). Each pixel of smoke, layer over layer, looked into the frame for what is behind it:
// four times as many pixels of four numbers each, and that, not the shading, was what the smoke's pass took its time for.
layout(location = 0) out highp float o_depth;
void main() { o_depth = textureLod(u_color, vec3(drawn.xy + gl_FragCoord.xy * one.xy * drawn.zw, float(v_layer)), 0.0).a; }
#else
void main() { // (one.z: 1: from that picture of the depths alone)
    const highp vec4 t = textureLod(u_color, vec3(drawn.xy + gl_FragCoord.xy * one.xy * drawn.zw, float(v_layer)), 0.0);
    gl_FragDepth = one.z > 0.5 ? t.r : t.a;
}
#endif
#else
layout(set = 2, binding = 0) uniform highp sampler2DArray u_small;
layout(location = 0) out vec4 o_color;
#include "curve.glsl"
void main() {
    vec4 c = textureLod(u_small, vec3(gl_FragCoord.xy * one.xy * drawn.zw, float(v_layer)), 0.0);
    if (max(max(c.r, c.a), max(c.g, c.b)) < 0.0001) discard; // (a step the eye does not see, on black)
    const float y = max(dot(c.rgb, BRIGHT), 1e-4);
    c.rgb *= curve(y) / y; // (kept as light)
    if (one.z < 0.5) c.rgb = pow(c.rgb, vec3(1.0 / 2.2));
    o_color = c;
}
#endif
