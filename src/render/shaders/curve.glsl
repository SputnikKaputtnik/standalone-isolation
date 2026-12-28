// The game's curve (render/grade.h) and the way back, on the brightness: what is kept as light goes over a picture that is toned already.
const vec3 BRIGHT = vec3(0.299, 0.587, 0.114);
float curve(float x) { return x < 0.25 ? 0.232727 * x / (0.25 - 0.2 * x) : 0.709091 * (x - 0.25) / (0.95 * x + 0.25) + 0.290909; }
float light_of(float y) {
    const float t = min((y - 0.290909) * 1.410256, 1.0);
    return y < 0.290909 ? y * 0.25 / (0.232727 + 0.2 * y) : (0.25 + 0.25 * t) / (1.0 - 0.95 * t);
}
// How bright what the frame has there is, as light: `y` is its brightness. What glows past white keeps by how much (BEYOND, tone.glsl).
float light_behind(vec3 c, float y) {
    // (`past` is of its strongest color: a deep red's brightness is so much the less.)
    const float most = max(c.r, max(c.g, c.b));
    const float dim = light_of(min(y, 0.947)), past = (most - 1.0) * (1.0 / 0.06);
    // (Over from the one to the other little by little: a deep red whose red is just full is far from white, and lay in hard patches where the smoothing put it now under 1, now over.)
    return past > 0.0 ? mix(dim, max(4.0 * exp2(min(past, 6.0)) * (y / most), dim), smoothstep(0.0, 0.5, past)) : dim;
}
// Light `s` (not toned; its alpha: how much it hides) over a picture `c` that is toned: what is to be added to `c`, and in alpha how much of `c` that hides. The brightness of both is mixed as
// light, as it is in the game (a lamp ten times white is still white behind smoke), and toned again; else (`mixed`) as pictures are.
vec4 over_toned(vec3 c, vec4 s, bool mixed) {
    const float y = max(dot(c, BRIGHT), 1e-3), y_s = max(dot(s.rgb, BRIGHT), 1e-4);
    if (!mixed) return vec4(s.rgb * (curve(y_s) / y_s), s.a);
    const float behind = light_behind(c, y), of_c = behind * (1.0 - s.a), by = of_c / y;
    // (Where there is next to no smoke the picture stays as it is: its own brightness is not quite what the curve makes of the light it is taken for, and very bright
    // skin or walls had an edge, there, that came with the faintest glow over them.)
    const float whole = of_c + y_s, was = curve(behind);
    const float k = curve(whole) * mix(1.0, y / max(was, 1e-3), of_c / max(whole, 1e-6)) / max(y * by + y_s, 1e-3);
    return vec4(s.rgb * k, 1.0 - by * k);
}
