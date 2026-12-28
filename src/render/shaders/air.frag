#version 450
// A lamp's light in the air, as the game has it: what lies on the sight between where it enters the beam and where it leaves it or meets something.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_texture_shadow_lod : require
precision highp float;
#include "haze.glsl"
#include "curve.glsl"
#include "beam.glsl"
#include "shadow.glsl"
layout(location = 0) in vec3 v_ray;
layout(location = 1) flat in vec3 v_from;
layout(location = 2) flat in vec3 v_light;
layout(location = 3) flat in int v_which;
layout(location = 4) flat in int v_view;
LAID;
layout(set = 2, binding = 0) uniform mediump sampler2D t_gobos;
layout(set = 2, binding = 1) uniform mediump sampler2DArrayShadow t_shadows;
layout(set = 2, binding = 2) uniform highp sampler2DArray u_color; // the frame; alpha: its depth
FRAME;
layout(set = 3, binding = 1) uniform Beams { Beam beams[MOST]; };

void main() {
    const Beam b = beams[v_which];
    const float len = length(v_ray);
    const vec3 d = v_ray / len;
    // As far as it reaches, and no farther than what stands there.
    const float middle = -dot(v_from, d), round_ = middle * middle - dot(v_from, v_from) + b.place.w * b.place.w;
    if (round_ <= 0.0) discard;
    const vec4 behind = FRAME_AT(v_view);
    float from = max(middle - sqrt(round_), 0.0), to = min(middle + sqrt(round_), FAR_OFF(behind) * len * gl_FragCoord.w);
    // Within its rim.
    const float ahead = dot(v_from, b.way.xyz), goes = dot(d, b.way.xyz);
    if (b.up.w > 0.5) {
        const vec2 at = vec2(-dot(v_from, b.across.xyz), dot(v_from, b.up.xyz)), by = vec2(-dot(d, b.across.xyz), dot(d, b.up.xyz));
        for (int k = 0; k < 4; k++) { // each side: ahead of it by `is`, and by so much more a metre on
            const float s = (k & 1) != 0 ? 1.0 : -1.0, is = ahead + s * at[k >> 1], more = goes + s * by[k >> 1], where = -is / (abs(more) > 1e-6 ? more : 1e-6);
            if (more > 0.0) from = max(from, where); else to = min(to, where);
        }
    } else {
        const float c = b.shape.x * b.shape.x, two = goes * goes - c, one_ = ahead * goes - c * dot(v_from, d), none = ahead * ahead - c * dot(v_from, v_from), root = one_ * one_ - two * none;
        if (root > 0.0) {
            const float r = sqrt(root), way = abs(two) > 1e-6 ? two : 1e-6, first = min((-one_ - r) / way, (-one_ + r) / way), last = max((-one_ - r) / way, (-one_ + r) / way);
            if (two < 0.0) from = max(from, first), to = min(to, last);  // across it
            else if (goes > 0.0) from = max(from, last);                 // out along it
            else to = min(to, first);
        } else if (two < 0.0) discard;
    }
    if (from >= to) discard;
    const bool picture = b.across.w > 0.5, shaded = b.shape.w > 0.0;
    const int steps = picture || shaded ? 9 : 6;
    // What has edges is asked at other places by the next pixel, and in the next frame, so that those do not lie in slabs: what smooths the frame over time makes one of them all.
    const float shift = picture || shaded ? fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))) + (one.w > 0.5 ? b.map.y : 0.0)) : 0.5;
    const float each = (to - from) / float(steps), mean = dot(b.light.rgb, vec3(1.0 / 3.0)), number = floor(b.across.w) - 1.0;
    vec3 all = vec3(0.0);
    float hides = 0.0;
    for (int k = 0; k < steps; k++) {
        const vec3 p = v_from + d * (from + each * (float(k) + shift));
        const float far = length(p), before = dot(p, b.way.xyz), past = max(far - b.way.w, 0.0);
        if (before <= 0.0) continue;
        const float x = min(past / max(b.place.w - b.way.w, 1e-3), 1.0);
        float much = (1.0 - x * x * (3.0 - 2.0 * x)) / (past * past + b.shape.z);
        if (b.up.w < 0.5) much *= smoothstep(0.0, 1.0, (before / max(far, 1e-4) - b.shape.x) / max(b.shape.y - b.shape.x, 1e-4));
        if (shaded) {
            const vec3 m = shadow_at(-p, vec3(0.0), b.across.xyz, b.up.xyz, b.way.xyz, b.map.x, b.place.w);
            much *= textureLod(t_shadows, vec4(m.xy, b.shape.w - 1.0, m.z), 0.0);
        }
        vec3 color = vec3(1.0);
        if (picture) {
            const vec2 at = vec2(-dot(p, b.across.xyz), dot(p, b.up.xyz)) / before;
            color = textureLod(t_gobos, (vec2(mod(number, 8.0), floor(number / 8.0)) + clamp(at * 0.5 + 0.5, 0.5 / 128.0, 1.0 - 0.5 / 128.0)) / 8.0, 0.0).rgb;
            color *= color;
        }
        const float weighs = clamp(much * dot(color, vec3(1.0 / 3.0)) * mean, 0.0, 1.0) * each * b.light.a;
        all += color * (much * weighs), hides += weighs;
    }
    LAY(vec4(v_light * all, min(hides, 1.0)), false, behind)
}
