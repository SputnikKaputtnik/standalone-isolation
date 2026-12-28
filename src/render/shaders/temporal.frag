#version 450
#extension GL_GOOGLE_include_directive : require
// Temporal antialiasing (render/temporal.h), after open-ac's (MIT): the new frame blended into the last ones, each pixel's
// history from where its depth says it was. Worked in about the display's space (square roots). Colors in half precision,
// places and depths in full.
// UPSCALE: the history and what is shown are larger than the frame. Each of their pixels takes the frame's samples around it,
// where the jitter put them, and the new frame counts for less the farther its nearest sample is.
layout(location = 0) flat in int v_layer;
layout(location = 1) in vec2 v_ndc;

layout(set = 2, binding = 0) uniform highp sampler2DArray u_color;   // linear; alpha: the depth (reversed: 0 nothing drawn)
layout(set = 2, binding = 1) uniform highp sampler2DArray u_history; // square roots; alpha: its depth
layout(set = 2, binding = 2) uniform highp sampler2DArray u_movers;  // what moved by itself (movers.frag)
layout(set = 2, binding = 3) uniform highp sampler2DArray u_left;    // and in the last frame
#ifdef ADDED // particles, drawn small (particles.cpp): onto what is shown, not into the history. Here, as adding them over the whole picture in a draw of its own cost the Quest twice as much
layout(set = 2, binding = 4) uniform highp sampler2DArray u_added;
layout(set = 2, binding = 5) uniform highp sampler2DArray u_depths; // the depth the frame has at each of its texels' middles (particles_under.frag, DEPTHS), if `added.w`
layout(set = 2, binding = 6) uniform highp sampler2DArray u_haze; // fog and beams of light alone, as large as u_added
#endif
#include "movers.glsl"

layout(set = 3, binding = 0) uniform Temporal {
    mat4 was_at[2]; // clip space this frame -> the last
    vec4 size;      // and one over it
    vec4 share;     // the new frame's: on the same surface, elsewhere; 1: there is a history; 1: the target encodes sRGB
    vec4 reach;     // standard deviations: on the same surface, elsewhere; and there this much more; 1: the sharp history
    vec4 motion;    // the new frame's share on the same surface as it moves; one over the pixels a frame that takes;
                    // 1: neighbors have different lamps (level.frag, faint); how much of the trust stays as it moves
    vec4 part;   // where in u_color the frame was drawn: its top left, its bottom right pixel
    vec4 before; // the part of u_history the last frame filled, and one over all of it
    vec4 near, far, corners; // the samples' weights: own, above, below, right; left; the corners
    vec4 up;                 // UPSCALE: the jitter, the frame's pixels; how fast a sample's weight falls; and the new frame's share
    vec4 movers;             // the size of u_movers and one over it; 0: nothing moved
    vec4 left;               // u_left's
    vec4 added;              // ADDED: the part of u_added that is used; 1: mixed as light; 1: u_depths is there
    vec4 haze;               // ADDED: 1: u_haze has something
};
#ifdef HISTORY_ALONE // (temporal_sharpen.frag then writes the target)
layout(location = 0) out highp vec4 o_history;
#else
layout(location = 0) out mediump vec4 o_color;
layout(location = 1) out highp vec4 o_history;
#endif

#ifdef ADDED
#include "curve.glsl"
// Smoke, fog and beams of light over the picture. They are kept as light, the picture is toned: so the brightness of both is mixed as light, as
// it is in the game (a lamp ten times white is still white behind smoke), and toned again.
vec3 through(vec3 c, vec4 s) {
    const float y = max(dot(c, BRIGHT), 1e-3), y_s = max(dot(s.rgb, BRIGHT), 1e-4);
    if (added.z < 0.5) return c * (1.0 - s.a) + s.rgb * (curve(y_s) / y_s); // (TemporalOptions::mixed)
    const float behind = light_behind(c, y), of_c = behind * (1.0 - s.a);
    const vec3 both = c * (of_c / y) + s.rgb;
    // (Where there is next to no smoke the picture stays as it is: its own brightness is not quite what the curve makes of the light it is taken for, and very bright
    // skin or walls had an edge, there, that came with the faintest glow over them.)
    const float whole = of_c + y_s, was = curve(behind);
    return both * (curve(whole) * mix(1.0, y / max(was, 1e-3), of_c / max(whole, 1e-6)) / max(dot(both, BRIGHT), 1e-3));
}
// Which depths the four texels of the small pictures about here have, and how much of each there is.
struct Four { ivec2 low, most; vec4 depths, by; bool rim; };
Four four_at(highp vec2 at) {
    Four o;
    const highp vec2 size_ = vec2(textureSize(u_added, 0).xy), p = at * added.xy * size_, used = max(floor(added.xy * size_ + 0.5), 1.0), to_frame = (part.zw - part.xy + 1.0) / used;
    o.low = ivec2(floor(p - 0.5)), o.most = ivec2(used) - 1, o.rim = false;
    const vec2 f = p - 0.5 - vec2(o.low);
    if (added.w > 0.5) { // (all four in one look)
        o.rim = any(lessThan(o.low, ivec2(0))) || any(greaterThanEqual(o.low, o.most));
        o.depths = o.rim ? vec4(0.0) : textureGather(u_depths, vec3((vec2(o.low) + 1.0) / size_, float(v_layer)), 0).wzxy;
    } else for (int k = 0; k < 4; k++) o.depths[k] = texelFetch(u_color, ivec3(ivec2(part.xy + (vec2(clamp(o.low + ivec2(k & 1, k >> 1), ivec2(0), o.most)) + 0.5) * to_frame), v_layer), 0).a;
    o.by = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y) + 0.02;
    return o;
}
vec4 apart_from(vec4 depths, highp float own) { return abs(depths - own) / max(max(depths, vec4(own)), vec4(1e-6)); }
vec4 shares(Four o, vec4 off) {
    const vec4 w = o.by * (1.0 - smoothstep(0.08, 0.2, off) * 0.999);
    return w / dot(w, vec4(1.0));
}
// What the small picture has here. Its texels each belong to the depth the frame has at their middle: at an edge only those count that lie as deep as this
// pixel, or the smoke behind a thing went over its edge, and the thing's shape into the smoke, in steps as large as those texels.
vec4 added_at(highp vec2 at, highp float own) {
    const highp vec2 size_ = vec2(textureSize(u_added, 0).xy), p = at * added.xy * size_;
    const vec4 plain = textureLod(u_added, vec3(p / size_, float(v_layer)), 0.0);
    if (max(plain.a, max(plain.r, max(plain.g, plain.b))) <= 0.0002) return vec4(0.0);
    const Four o = four_at(at);
    const vec4 off = apart_from(o.depths, own);
    if (o.rim || all(lessThan(off, vec4(0.08)))) return plain;
    const vec4 w = shares(o, off);
    vec4 sum = vec4(0.0);
    for (int k = 0; k < 4; k++) sum += texelFetch(u_added, ivec3(clamp(o.low + ivec2(k & 1, k >> 1), ivec2(0), o.most), v_layer), 0) * w[k];
    return sum;
}
// Fog and beams go onto each of the frame's samples, by its own depth, before they are blended with the last frames': they do not move by themselves, and where they
// end at a thing is then smoothed over time with the thing's edge. After it, that edge had the frame's own steps, twice as large as what is shown and more.
int hazed_ = 0; // 0: none here; 1: the same for all samples here; 2: by their depths
vec4 haze_, haze_of[4];
Four haze_at;
void find_haze(highp vec2 at, highp vec4 around, highp float own) { // the depths of the samples there will be
    if (haze.x < 0.5) return;
    haze_ = textureLod(u_haze, vec3(at * added.xy, float(v_layer)), 0.0);
    if (max(haze_.a, max(haze_.r, max(haze_.g, haze_.b))) <= 0.0002) return;
    hazed_ = 1, haze_at = four_at(at);
    if (haze_at.rim || (all(lessThan(apart_from(haze_at.depths, own), vec4(0.08))) && all(lessThan(apart_from(around, own), vec4(0.08))))) return;
    hazed_ = 2;
    for (int k = 0; k < 4; k++) haze_of[k] = texelFetch(u_haze, ivec3(clamp(haze_at.low + ivec2(k & 1, k >> 1), ivec2(0), haze_at.most), v_layer), 0);
}
vec3 hazed(vec4 s) {
    if (hazed_ == 1) return through(s.rgb, haze_);
    const vec4 w = shares(haze_at, apart_from(haze_at.depths, s.a));
    return through(s.rgb, haze_of[0] * w.x + haze_of[1] * w.y + haze_of[2] * w.z + haze_of[3] * w.w);
}
#define FRAME_AT(s) corner(s) // (the corners, where they are looked at)
vec3 corner(vec4 s) { return hazed_ == 0 ? s.rgb : hazed(s); }
#endif
const mediump float OWN_MOVES = 0.8; // how much of the trust below goes as a thing moves by itself, two pixels a frame: its light changes, too

// Luma and two chromas: the colors around a pixel vary mostly in luma, so a box in these fits them closely.
mediump vec3 to_ycc(mediump vec3 c) { return vec3(dot(c, vec3(0.25, 0.5, 0.25)), 0.5 * (c.r - c.b), dot(c, vec3(-0.25, 0.5, -0.25))); }
mediump vec3 from_ycc(mediump vec3 c) {
    const mediump float t = c.x - c.z;
    return vec3(t + c.y, c.x + c.z, t - c.y);
}

// Catmull-Rom's 4 x 4 in five bilinear looks (its corners, a small share, left out).
mediump vec3 history_at(vec2 uv) {
    const float layer = float(v_layer);
    const vec2 p = uv * before.xy, last = before.xy - 0.5;
    if (reach.w < 0.5) return textureLod(u_history, vec3(clamp(p, vec2(0.5), last) * before.zw, layer), 0.0).rgb;
    const vec2 c = floor(p - 0.5) + 0.5, f = p - c;
    const vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    const vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    const vec2 at0 = max(c - 1.0, vec2(0.5)) * before.zw, at3 = min(c + 2.0, last) * before.zw, at12 = clamp(c + w2 / w12, vec2(0.5), last) * before.zw;
    const mediump float m = w12.x * w12.y, l = w0.x * w12.y, r = w3.x * w12.y, t = w12.x * w0.y, b = w12.x * w3.y;
    mediump vec3 sum = textureLod(u_history, vec3(at12, layer), 0.0).rgb * m;
    const mediump vec3 cl = textureLod(u_history, vec3(at0.x, at12.y, layer), 0.0).rgb, cr = textureLod(u_history, vec3(at3.x, at12.y, layer), 0.0).rgb;
    const mediump vec3 ct = textureLod(u_history, vec3(at12.x, at0.y, layer), 0.0).rgb, cb = textureLod(u_history, vec3(at12.x, at3.y, layer), 0.0).rgb;
    sum += cl * l + cr * r + ct * t + cb * b;
    return max(sum / (m + l + r + t + b), vec3(0.0));
}

#define LOOK(x, y) texelFetch(u_color, ivec3(clamp(here + ivec2(x, y), ivec2(part.xy), ivec2(part.zw)), v_layer), 0)

#ifndef ADDED
#define FRAME_AT(s) (s).rgb
#endif
mediump vec3 seen(vec3 c) { return to_ycc(sqrt(max(c, vec3(0.0)))); }

void main() {
    const vec2 uv = gl_FragCoord.xy * size.zw;
#ifdef UPSCALE
    const highp vec2 from = uv * (part.zw - part.xy + 1.0) + up.xy;
    const ivec2 nearby = ivec2(floor(from)), here = nearby + ivec2(part.xy);
    const mediump vec2 off_by = vec2(nearby) + 0.5 - from; // the nearest sample from here
    vec4 own = LOOK(0, 0);
#else
    const ivec2 here = ivec2(gl_FragCoord.xy) + ivec2(part.xy);
    vec4 own = texelFetch(u_color, ivec3(here, v_layer), 0);
#endif
    vec4 n = LOOK(0, -1), s = LOOK(0, 1), e = LOOK(1, 0), w = LOOK(-1, 0);
#ifdef ADDED
    find_haze(uv, vec4(n.a, s.a, e.a, w.a), own.a);
    if (hazed_ != 0) for (int i = 0; i < 5; i++) { // (one piece of code for all five: written out, this shader was twice as long)
        const vec3 with = hazed(i == 0 ? own : i == 1 ? n : i == 2 ? s : i == 3 ? e : w);
        if (i == 0) own.rgb = with; else if (i == 1) n.rgb = with; else if (i == 2) s.rgb = with; else if (i == 3) e.rgb = with; else w.rgb = with;
    }
#endif
    mediump vec3 y = seen(own.rgb), c = max(from_ycc(y), vec3(0.0));
    float depth = own.a;
    if (share.z > 0.5) {
        const mediump vec3 yn = seen(n.rgb), ys = seen(s.rgb), ye = seen(e.rgb), yw = seen(w.rgb);
        const mediump vec3 mean = (y + yn + ys + ye + yw) * 0.2;
        const mediump vec3 dy = y - mean, dn = yn - mean, ds = ys - mean, de = ye - mean, dw = yw - mean;
        const mediump vec3 deviation = sqrt((dy * dy + dn * dn + ds * ds + de * de + dw * dw) * 0.2);
        // (Half its own and half its four neighbors', who have the other half of the faint lamps: what stands in for the last frames where there are none, or a checkerboard was seen there.)
        const mediump vec3 both = mix(y, mean * 0.625 + y * 0.375, motion.z);
        // The samples around weighed by how far from this pixel's middle each was really taken.
#ifdef UPSCALE
        // (Five of them, or with the CORNERS nine: those cost four looks more of what is most of the pass, and add little.)
        const mediump vec4 g = exp(-up.z) * exp(-2.0 * up.z * vec4(-off_by.y, off_by.y, off_by.x, -off_by.x)); // over the nearest one's
        y += yn * g.x + ys * g.y + ye * g.z + yw * g.w;
        mediump float all_of = 1.0 + g.x + g.y + g.z + g.w;
#ifdef CORNERS
        const mediump vec4 k = g.xxyy * g.wzwz; // (a corner's weight: that of the way up or down times that of the way aside)
        y += seen(FRAME_AT(LOOK(-1, -1))) * k.x + seen(FRAME_AT(LOOK(1, -1))) * k.y + seen(FRAME_AT(LOOK(-1, 1))) * k.z + seen(FRAME_AT(LOOK(1, 1))) * k.w;
        all_of += k.x + k.y + k.z + k.w;
#endif
        y /= all_of;
        const mediump float counts = exp(-up.w * dot(off_by, off_by));
#else
        y = y * near.x + yn * near.y + ys * near.z + ye * near.w + yw * far.x + seen(FRAME_AT(LOOK(-1, -1))) * corners.x + seen(FRAME_AT(LOOK(1, -1))) * corners.y +
            seen(FRAME_AT(LOOK(-1, 1))) * corners.z + seen(FRAME_AT(LOOK(1, 1))) * corners.w;
        const mediump float counts = 1.0;
#endif
        c = max(from_ycc(mix(y, both, motion.z)), vec3(0.0));
        // At an edge the nearest around: its history moves with what is in front. (Only there: along a floor the nearest
        // is always the same neighbor, and its little too much motion would add up over the frames blended.)
        const float nearest = max(max(n.a, s.a), max(e.a, w.a));
        vec2 beside = vec2(0.0); // (and what moves is looked up there: here its picture may have nothing yet)
        if (nearest > depth * 1.1) depth = nearest, beside = n.a == nearest ? vec2(0, -1) : s.a == nearest ? vec2(0, 1) : e.a == nearest ? vec2(1, 0) : vec2(-1, 0);
        const vec4 last = was_at[v_layer] * vec4(v_ndc, depth, 1.0);
        vec3 there = last.xyz / last.w;
        const vec3 stood = there;
        if (movers.x > 0.0) there = moved_from(u_movers, movers, uv + beside / (part.zw - part.xy + 1.0), float(v_layer), vec3(v_ndc, depth), there);
        const vec2 was = vec2(there.x, -there.y) * 0.5 + 0.5;
        if (last.w > 0.0 && all(greaterThanEqual(was, vec2(0.0))) && all(lessThanEqual(was, vec2(1.0)))) {
            // The same surface when one of the four depths there is what this one's was.
            const float expected = there.z;
            const vec4 off = abs(textureGather(u_history, vec3(clamp(was * before.xy, vec2(1.0), before.xy - 1.0) * before.zw, float(v_layer)), 3) - expected);
            const mediump float apart = min(min(off.x, off.y), min(off.z, off.w)) / max(expected, 1e-5);
            mediump float same = depth > 0.0 ? 1.0 - smoothstep(0.02, 0.06, apart) : 0.0, fresh = share.y;
            const bool moves = mover;
            if (moves) same = 1.0 - smoothstep(0.004, 0.015, apart); // (what moves passes close before itself: an arm, a lapel)
            if (left.x > 0.0) {
                // What a mover was in front of in the last frame: next to nothing of the history there is this surface's, though one
                // of the four depths may be, or all of them if the mover is seen through (the card's print over a hand). Only by movers:
                // elsewhere all is as it was. Behind one that is still there, it goes on being seen through it.
                const vec4 before_it = textureGather(u_left, vec3(clamp(was * left.xy, vec2(1.0), left.xy - 1.0) * left.zw, float(v_layer)), 3);
                bool covered = any(greaterThan(abs(before_it), vec4((moves ? 1.03 : 1.02) * expected)));
                // (That picture has only what was to be seen: solid, it was what this pixel showed, however near it lay. A thing on the floor left itself there.)
                if (!moves && !covered && screen == 0.0 && any(greaterThan(before_it, vec4(0.0))))
                    covered = any(bvec4(uvec4(greaterThan(before_it, vec4(0.0))) * uvec4(lessThan(textureGather(u_left, vec3(clamp(was * left.xy, vec2(1.0), left.xy - 1.0) * left.zw, float(v_layer)), 2), vec4(1.5))))); // (else a screen)
                if (covered) same = 0.0, fresh = 0.8;
            }
            const mediump float moving = min(length((was - uv) * size.xy) * motion.y, 1.0), still = same * mix(1.0, motion.w, moving) * (moves ? 1.0 - OWN_MOVES * min(length((there.xy - stood.xy) * size.xy) * 0.25, 1.0) : 1.0);
            const mediump vec3 most = deviation * mix(reach.y, reach.x, still) + reach.z * still;
            const mediump vec3 held = clamp(to_ycc(history_at(was)), mean - most, mean + most);
            c = max(from_ycc(mix(held, mix(y, both, motion.z * (1.0 - same)), mix(fresh, max(mix(share.x * counts, motion.x, moving), screen), same))), vec3(0.0));
        }
    }
#ifndef HISTORY_ALONE
    mediump vec3 light = c * c;
#ifdef ADDED
    const highp vec4 before_it = added_at(gl_FragCoord.xy * size.zw, own.a);
    if (max(before_it.a, max(before_it.r, max(before_it.g, before_it.b))) > 0.0002) light = through(light, before_it);
#endif
    o_color = vec4(share.w > 0.5 ? light : pow(light, vec3(1.0 / 2.2)), 1.0);
#endif
    o_history = vec4(c, depth);
}
