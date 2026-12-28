#include "curve.glsl"
// Light in the colours the display is to have it in (tone.glsl), as bright as it was: what the particles' small picture keeps, toned as it goes over the frame.
// The table's first steps are too coarse to tell a hue by: of next to no light only one colour would be left, red or blue rims about all smoke. That keeps its own.
vec3 as_light(vec3 x) {
    const vec3 y = vec3(0.299, 0.587, 0.114), seen = toned(x);
    const float much = dot(seen, y);
    const vec3 light = mix(min(x, vec3(500.0)), seen * min(dot(x, y) / max(much, 1e-6), 500.0), smoothstep(5e-5, 1e-3, much)); // (500: many lie over each other, and the picture holds 65504)
    // A strong colour is brighter than the display can have it: `seen` has lost of its strongest part what is over 1. Made as bright as it was, it got that back in its other parts, and once
    // more as it went over the frame: a flare's orange glow was yellow. So such a one keeps its own hue, and is cut but once, by the display. (20: as `toned` has it; past it all is white.)
    const vec3 own = min(x, vec3(20.0));
    const float bright = max(dot(own, y), 1e-6), top = max(own.r, max(own.g, own.b)) * curve(bright) / bright;
    return mix(light, own * min(dot(x, y) / bright, 25.0), smoothstep(1.0, 1.25, top));
}
