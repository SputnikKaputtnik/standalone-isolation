#version 450
// As the game has it: two pictures over each other, stirred by a third that says which way they flow; lit from one side; and light at its rim.
// What it gives is as bright whatever the exposure.
#extension GL_GOOGLE_include_directive : require
precision highp float;
layout(location = 0) in vec3 v_normal;
layout(location = 1) in vec3 v_to_eye;
layout(location = 2) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 2, binding = 0) uniform mediump sampler2D t_picture;
layout(set = 2, binding = 1) uniform mediump sampler2D t_detail;
layout(set = 2, binding = 2) uniform mediump sampler2D t_flow; // its red and green: which way
layout(set = 2, binding = 3) uniform mediump sampler3D t_grade;
#include "tone.glsl"
layout(set = 3, binding = 1) uniform Planet {
    vec4 light;    // the way to it; 1: it is lit by that
    vec4 flows;    // how far through its two turns it is; the flow picture's scale, how far it pushes
    vec4 slides;   // how far the picture and the detail have moved; the detail's scale; 1: it flows
    vec4 rim;      // its colour, on the lit side; how narrow
    vec4 dark_rim; // and on the other
    vec4 fades;    // where the light begins, how it falls; how clear it is at the rim: a power; and how opaque it is
    vec4 shows;    // its tint, how bright; 
    vec4 how;      // how much more its rim has against the light; 1: the target encodes sRGB itself
};

vec4 stirred(sampler2D of, vec2 at, vec2 push, vec2 through, float share) { return mix(texture(of, at - push * through.x), texture(of, at - push * through.y), share); }

void main() {
    const vec3 n = normalize(v_normal), v = normalize(v_to_eye);
    vec4 c;
    const vec2 at = v_uv + vec2(slides.x, 0.0);
    if (slides.w > 0.5) {
        const vec2 lies = v_uv + vec2(slides.y, 0.0);
        const float share = abs(0.5 - flows.x) * 2.0;
        c = stirred(t_picture, at, (texture(t_flow, at * flows.z).rg * 2.0 - 1.0) * flows.w, flows.xy, share)
          * stirred(t_detail, lies * slides.z, (texture(t_flow, lies * flows.z).rg * 2.0 - 1.0) * flows.w, flows.xy, share);
    } else c = texture(t_picture, at);
    c.rgb *= c.rgb, c.rgb *= c.rgb;
    const float faces = max(abs(dot(v, n)), 0.075), edge = min(faces * pow(1.0 - min(faces, 1.0), rim.w), 1.0);
    const float lit = light.w > 0.5 ? pow(clamp((dot(n, light.xyz) - fades.x) / (1.0 - fades.x), 0.0, 1.0), fades.y) : 1.0;
    const vec3 glow = rim.rgb * min(lit * edge, 1.0);
    const vec3 color = c.rgb * lit + glow * (1.0 + how.x * clamp(-dot(v, light.xyz), 0.0, 1.0)) + dark_rim.rgb * edge;
    const float a = c.a * pow(faces * fades.z, fades.z), cover = clamp(2.0 * a * a * fades.w, 0.0, 1.0);
    vec3 shown = toned(color * shows.rgb * shows.w);
    if (how.y < 0.5) shown = pow(clamp(shown, 0.0, 1.0), vec3(1.0 / 2.2));
    o_color = vec4(shown * cover, cover);
}
