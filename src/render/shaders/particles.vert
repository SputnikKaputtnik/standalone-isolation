#version 450
// ROUND: smoke as soft balls: the quad only covers what the ball may be seen in, however near it is (particles.frag).
// LAID: those its processor moves instead, each as that has it now, in the emitter's space.
// The game's particles that its GPU moves by itself: where one is follows from the time, its own random number and the
// system's numbers alone. Worked out as its shaders do (docs/RENDERER.md "Particles"). Lit here, once a corner.
#ifdef MULTIVIEW
#extension GL_EXT_multiview : require
#endif
#extension GL_GOOGLE_include_directive : require
#include "particles.glsl"
#ifdef LAID
layout(location = 0) in vec3 a_at;
layout(location = 1) in vec3 a_goes;
layout(location = 2) in vec3 a_life; // its random number, its age, how old it gets (s)
#else
layout(location = 0) in float a_seed;
#endif
layout(set = 1, binding = 1) uniform Views { mat4 view_proj[2]; vec4 eyes[2]; };
PARTICLES(set = 1);
#define LAMP_SHADOWS (kind.z > 0.5)
#include "light_by.glsl"
layout(location = 0) out vec4 v_color;
layout(location = 1) out vec4 v_uv; // in this picture of its film and in the next
layout(location = 2) out vec2 v_mix; // how much of the next one; its age (s)
layout(location = 3) out float v_depth;
layout(location = 4) flat out int v_view;
#ifdef ROUND
layout(location = 5) out vec3 v_ray;        // from the eye
layout(location = 6) flat out vec4 v_ball;  // its middle from the eye; its radius
layout(location = 7) flat out vec3 v_wisps; // where in the noise its own are
#endif

const float kRound = 6.2831853;

#if defined(LAID) && !defined(ROUND)
// Which way a card lies that stays (`stay`): it faces where the eyes were as it began, so it is never seen to turn while they look at it, and the cards of
// a cloud, begun at different times, do not all lie one way. One that the eyes have gone far round comes after them, but stays aside by up to `stay.z`: the
// more the farther round they are, and near the eyes it is left nearly as it lies. w: how much of it is seen, less the more it is seen from its edge.
vec4 stays_facing(vec3 at, float age) {
    const float k = clamp(age / max(stay.y, 1e-3), 0.0, 6.999);
    const int i = int(k);
    const vec3 from = mix(stood[i].xyz, stood[i + 1].xyz, k - float(i)) - at, sight = middle.xyz - at;
    const float away = length(sight);
    const vec3 v = sight / max(away, 1e-4);
    vec3 n = dot(from, from) > 1e-6 ? normalize(from) : v;
    const float a = acos(clamp(dot(n, v), -1.0, 1.0)), most = mix(stay.w, stay.z, smoothstep(0.6, 2.5, away)), aside = most * tanh(a / most), s = sin(a);
    if (a > 1e-3) n = s > 0.02 ? normalize(v * sin(a - aside) + n * sin(aside)) : v;
    return vec4(n, smoothstep(0.12, 0.4, abs(dot(n, v))));
}
#endif

void main() {
#ifdef MULTIVIEW
    const int view = int(gl_ViewIndex);
#else
    const int view = 0;
#endif
    const vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    v_color = vec4(0.0), v_uv = vec4(0.0), v_mix = vec2(0.0), v_depth = 0.0, v_view = view;
    gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
    // Its random numbers, as the game has each.
    const float own = time.z;
#ifdef LAID
    const float a_seed = a_life.x;
#endif
    const vec4 a = fract(a_seed * vec4(125072.0, 66512.0, 82192.0, 51472.0) - own);
    const vec4 b = fract(a_seed * vec4(37072.0, 120528.0, 150832.0, 20336.0) + own);
    const vec2 c = fract(a_seed * own * vec2(115104.0, 150160.0));
#ifdef LAID
    const float t = a_life.y, part = t / max(a_life.z, 1e-3);
    if (part <= 0.0 || part >= 1.0) return;
    // Where smoke covers the view many times over only some of them are drawn, each the same ones all its life.
    const float drawn = clamp((around.z * 1.1 - fract(a_seed * 57.31)) * 10.0, 0.0, 1.0), stronger = 1.0 / clamp(around.z * 1.1 - 0.05, 0.05, 1.0);
    if (drawn <= 0.0) return;
#else
    // How far through its life it is: one begins as the one before ends, but none after the system's end.
    const bool once = mod(swing.w, 2.0) > 0.5;
    const float whole = mix(life.x, life.y, c.x), first = once ? 0.0 : b.z * whole, since = time.x - first;
    if (since <= 0.0 || (kind.w > 0.0 ? floor((once ? 0.0 : since) / whole) * whole + first > kind.w || (once && since >= whole) : once ? since >= whole : floor((time.y - first) / whole) * whole + first <= time.x)) return;
    const float part = fract(since / whole), t = part * whole;
#endif
    const float big = mix(mix(size.x, size.y, c.y), mix(size.z, size.w, c.y), part);
    if (big < 1e-4) return;

    const mat3 turned = mat3(row0.xyz, row1.xyz, row2.xyz); // (its rows: a vector goes before it)
#ifdef LAID
    const vec3 at = a_at * turned + vec3(row0.w, row1.w, row2.w), goes = a_goes * turned;
#else
    vec3 from;
    const vec2 about = vec2(sin(b.x * kRound), cos(b.x * kRound));
    if (area.w > 3.5) from = (a.xyz - 0.5) * area.xyz;
    else if (area.w > 1.5) {
        const float up = 2.0 * c.y - 1.0, left = 1.0 - a.x;
        from = vec3(about * sqrt(max(1.0 - up * up, 0.0)), up) * area.xyz * (area.w > 2.5 ? 1.0 : 1.0 - left * left * left);
    } else from = vec3(about * area.xy * (area.w > 0.5 ? 1.0 : 1.0 - (1.0 - a.x) * (1.0 - a.x)), (a.z - 0.5) * area.z);
    vec3 at = from * turned + vec3(row0.w, row1.w, row2.w);
    const float pull = mix(fall.x, fall.y, b.y);
    vec3 goes = wind.xyz * (2.0 * t) - vec3(0.0, 2.0 * pull * t, 0.0);
    if (launch.w > 0.5) {
        const float round_ = (a_seed * 16.0 + own) * kRound, straight = 1.0 - 2.0 * mix(fall.z, fall.w, a.z), slowed = t * launch.z + 1.0;
        vec3 way = vec3(vec2(sin(round_), cos(round_)) * sqrt(max(1.0 - straight * straight, 0.0)), straight);
        if (swing.w > 1.5) { // out from where it begins: what turns the z axis that way turns this
            const vec3 out_ = normalize(area.w > 1.5 ? from : vec3(from.xy, 0.0)), about_ = vec3(-out_.y, out_.x, 0.0);
            way = way * out_.z + cross(about_, way) + about_ * (dot(about_, way) / max(1.0 + out_.z, 1e-3));
        }
        way = way * turned;
        if (launch.w > 1.5) { // from the first speed to the second in half its life, to the third in the rest
            const vec3 at_ = vec3(mix(launch.x, launch.y, a.w), mix(speeds.x, speeds.y, a.w), mix(speeds.z, speeds.w, a.w));
            const float early = min(2.0 * part, 1.0), late = max(2.0 * part - 1.0, 0.0), a_half = 0.5 * whole;
            at += way * (a_half * (early * mix(at_.x, 0.5 * (at_.x + at_.y), early) + late * mix(at_.y, 0.5 * (at_.y + at_.z), late)));
            goes += way * (part < 0.5 ? mix(at_.x, at_.y, early) : mix(at_.y, at_.z, late));
        } else {
            const vec3 thrown = way * mix(launch.x, launch.y, a.w);
            at += thrown * (t / slowed);
            goes += thrown / (slowed * slowed);
        }
    } else goes.y += 2.0 * a.y;
    at += wind.xyz * (t * t) - vec3(0.0, pull * t * t, 0.0);

#endif
    const float away = distance(at, middle.xyz);
    float seen = far.w > 0.5 ? 1.0 : 1.0 - clamp((away - 0.9 * shape.y) / (0.1 * shape.y), 0.0, 1.0);
    if (near.y > 0.0) seen *= clamp((away - near.z) / (near.y - near.z), 0.0, 1.0);
    seen *= part < shape.z ? part / shape.z : part >= shape.w ? (1.0 - part) / (1.0 - shape.w) : 1.0;
    if (tint_mid.w > 0.5) {
        const vec3 along = across.w > 0.5 && across.w < 2.5 ? vec3(row0.z, row1.z, row2.z) : goes;
        const float ahead = clamp(abs(dot(normalize(along), normalize(middle.xyz - at))) - 0.5, 0.0, 1.0);
        seen *= (1.0 - 2.0 * ahead) * (1.0 - 2.0 * ahead);
    }
#ifdef LAID
    seen *= drawn;
    if (tint.w > 0.0) seen = min(seen * stronger, 1.0);
#endif
    if (seen < 0.005) return;
    float edge_on = 1.0;

#ifdef ROUND
    v_ray = vec3(0.0), v_ball = vec4(0.0), v_wisps = vec3(0.0);
    // Where its middle is and which way it is long. A card lies about `at` as its numbers say, seen from the eyes; a ball as they say, too, but by the
    // world: across is some level way of its own, so nothing of it turns with the head.
    vec2 put = vec2(-0.5 * swing.z * shape.x, -0.5 * frames.w);
    if (swing.y != 0.0 || sway.y != 0.0) {
        const vec3 k = fract(a_seed * vec3(7817.0, 4157.0, 5137.0) - own);
        put += mix(sway.x, sway.y, k.x);
        put.x += sin(part * mix(sway.z, sway.w, k.y) * kRound) * mix(swing.x, swing.y, k.z);
    }
    const bool along_ = across.w < 0.5 || across.w > 2.5;
    const float fast = length(goes);
    vec3 up = vec3(0.0, 1.0, 0.0), x = vec3(cos(b.x * kRound), 0.0, sin(b.x * kRound));
    float radius = big * 0.5 * sqrt(abs(shape.x)), longer = 1.0; // (how many times as long as it is wide)
    if (along_) {
        radius = big * 0.5 * abs(shape.x), longer = clamp((across.w < 0.5 ? fast : 1.0) / max(abs(shape.x), 0.01), 0.5, 8.0);
        if (fast > 1e-4) up = goes / fast;
        x = normalize(cross(up, abs(up.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : x)), put.y *= across.w < 0.5 ? fast : 1.0;
    } else {
        const float spin = near.w * a.w * kRound + t * (mix(turn.x, turn.y, b.w) + (turn.z + turn.w * (2.0 * b.w - 1.0)) / (1.0 + t * near.x));
        put = vec2(put.x * cos(spin) - put.y * sin(spin), put.y * cos(spin) + put.x * sin(spin));
    }
    const vec3 ball = at - (x * put.x + up * put.y) * big;
    // The quad: across the sight, as large as it may be seen, longer that way that it is.
    const vec3 to = ball - eyes[view].xyz;
    const float off = length(to);
    const vec3 ahead = to / max(off, 1e-4), beside = up - ahead * dot(up, ahead);
    const float end_on = abs(dot(up, ahead)), deep = radius * length(vec2(longer * end_on, sqrt(max(1.0 - end_on * end_on, 0.0)))), before = max(off - deep, 0.08);
    const vec3 q = dot(beside, beside) > 1e-4 ? normalize(beside) : normalize(cross(ahead, abs(ahead.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 0.0, 1.0))), p = cross(ahead, q);
    const vec2 tall = radius * vec2(1.0, length(vec2(longer * sqrt(max(1.0 - end_on * end_on, 0.0)), end_on)));
    const vec2 wide = off > deep * 1.05 ? min(tall * inversesqrt(max(off * off - deep * deep, 1e-6)), vec2(3.5)) : vec2(3.5); // (within it, all that is ahead)
    const vec3 place = eyes[view].xyz + (ahead + p * ((corner.x * 2.0 - 1.0) * wide.x) + q * ((corner.y * 2.0 - 1.0) * wide.y)) * before;
    // All of it as if shorter that way, by as much as it is longer: a round ball again, and the sight's shares of the way through it stay what they are.
    const vec3 ray = place - eyes[view].xyz;
    const float less = 1.0 / longer - 1.0;
    v_ray = ray + up * (dot(ray, up) * less), v_ball = vec4(to + up * (dot(to, up) * less), radius);
    v_wisps = a.xyz * 7.0 + vec3(0.0, -0.06, 0.02) * t; // (they go on changing as it rises)
#else
    vec2 put = corner;
    if (upward.w > 0.5 && fract(c.x + a.y) > 0.5) put.x = 1.0 - put.x;
    if (upward.w > 1.5 && fract(b.x + a.y) > 0.5) put.y = 1.0 - put.y;
    put = vec2((put.x - 0.5 - 0.5 * swing.z) * shape.x, put.y - 0.5 - 0.5 * frames.w);
    if (swing.y != 0.0 || sway.y != 0.0) {
        const vec3 k = fract(a_seed * vec3(7817.0, 4157.0, 5137.0) - own);
        put += mix(sway.x, sway.y, k.x);
        put.x += sin(part * mix(sway.z, sway.w, k.y) * kRound) * mix(swing.x, swing.y, k.z);
    }
    vec3 x, y;
#ifdef LAID
    const vec4 own_way = stay.x > 0.5 ? stays_facing(at, t) : vec4(0.0);
#else
    const vec4 own_way = vec4(0.0);
#endif
    if (across.w < 0.5 || across.w > 2.5) { // along its way, by its speed drawn out or not
        y = across.w < 0.5 ? goes : goes * inversesqrt(max(dot(goes, goes), 1e-12));
        x = cross(goes, stay.x > 0.5 ? own_way.xyz : across.xyz - at); // (across: what cards face, for these)
        x *= inversesqrt(max(dot(x, x), 1e-12));
    } else {
        if (across.w < 1.5 && stay.x > 0.5) { // each as it faced when it began
            // (Right over the head or under it, about an upright of its own: the world's would have it spin there.)
            const vec3 up_ = stay.x > 1.5 ? vec3(0.0, 1.0, 0.0) : normalize(mix(vec3(0.0, 1.0, 0.0), vec3(cos(b.x * kRound), 0.0, sin(b.x * kRound)), smoothstep(0.85, 0.98, abs(own_way.y))));
            x = cross(up_, own_way.xyz), x *= inversesqrt(max(dot(x, x), 1e-6)), y = stay.x > 1.5 ? up_ : cross(own_way.xyz, x);
            edge_on = stay.x > 1.5 ? 1.0 : own_way.w;
        } else if (across.w < 1.5 && dot(upward.xyz, upward.xyz) < 0.25) { // each by itself, towards that place
            const vec3 to = normalize(across.xyz - at);
            x = cross(vec3(0.0, 1.0, 0.0), to), x *= inversesqrt(max(dot(x, x), 1e-6)), y = cross(to, x);
        } else if (across.w < 1.5) x = across.xyz, y = upward.xyz;
        else x = vec3(row0.x, row1.x, row2.x), y = normalize(cross(vec3(row0.z, row1.z, row2.z), x));
        const float spin = near.w * a.w * kRound + t * (mix(turn.x, turn.y, b.w) + (turn.z + turn.w * (2.0 * b.w - 1.0)) / (1.0 + t * near.x));
        put = vec2(put.x * cos(spin) - put.y * sin(spin), put.y * cos(spin) + put.x * sin(spin));
    }
    vec3 place = at - (x * put.x + y * put.y) * big;
    if (far.w > 0.5) place = middle.xyz + normalize(place - far.xyz) * 1900.0; // (short of the farthest there is)
#endif
    gl_Position = view_proj[view] * vec4(place, 1.0);
    v_depth = gl_Position.z;
    // Out of this eye's sight as a whole, whichever of its corners this is: not lit. (Three in four are, and light is most of the work.)
    const vec4 middle_at = view_proj[view] * vec4(at, 1.0);
#ifdef ROUND
    const float reach = distance(ball, at) + radius * max(longer, 1.0);
#else
    const float reach = distance(place, at) + big * (length(x) * abs(shape.x) + length(y));
#endif
    const vec3 right = vec3(view_proj[view][0].x, view_proj[view][1].x, view_proj[view][2].x), over = vec3(view_proj[view][0].y, view_proj[view][1].y, view_proj[view][2].y);
    if (far.w < 0.5 && (middle_at.w < -reach || abs(middle_at.x) > middle_at.w + reach * (1.0 + length(right)) || abs(middle_at.y) > middle_at.w + reach * (1.0 + length(over)))) return;
    const vec3 hue = tint_end.w <= 0.0 ? mix(tint.rgb, tint_end.rgb, part) : part < tint_end.w ? mix(tint.rgb, tint_mid.rgb, part / tint_end.w)
                   : mix(tint_mid.rgb, tint_end.rgb, (part - tint_end.w) / max(1.0 - tint_end.w, 1e-3));
    v_mix.y = t;
    v_color = vec4((more.x > 0.5 ? light_at(at) * middle.w + light_around(around) : vec3(1.0)) * hue * mix(life.z, life.w, part), seen);
    v_color.a *= edge_on;
#ifdef LAID
    if (tint.w <= 0.0) v_color.rgb *= stronger;
#endif
#ifdef ROUND
    const vec2 in_it = vec2(0.5);
#else
    const vec2 in_it = corner;
#endif
    v_uv = vec4(in_it, in_it);
    if (frames.x > 0.5) {
        const float through = more.z > 0.5 ? floor(fract(a.x + c.y) * frames.x) : frames.x * part * frames.z, now = floor(through), wide = floor(frames.x / frames.y);
        const vec2 k = mod(vec2(now, now + 1.0), frames.x), row = floor(k / wide), column = k - row * wide;
        v_uv = vec4((in_it.x + column.x) / wide, (in_it.y + row.x) / frames.y, (in_it.x + column.y) / wide, (in_it.y + row.y) / frames.y);
        v_mix.x = through - now;
    }
}
