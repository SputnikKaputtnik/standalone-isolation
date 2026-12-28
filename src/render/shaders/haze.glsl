// What the shaders of the haze are told (src/render/haze.cpp): balls of fog, and beams of light in dusty air.
const int MOST = 64; // of one kind at a time (kMostAtOnce)
#define VIEWS layout(set = 1, binding = 1) uniform Views { mat4 view_proj[2]; vec4 eyes[2]; /* 0's w: the exposure */ }
#define FRAME layout(set = 3, binding = 0) uniform Frame { vec4 drawn, one; } /* where in it the frame was drawn: top left, size; one over the picture's size; z: 1: it is a picture of the depths alone, in red; w: the haze has a picture of its own, 1: mixed as light, 2: as pictures are, 3: left as light, which a pass of its own mixes */
#define DEPTH_IN(t) (one.z > 0.5 ? (t).r : (t).a)
#define FRAME_AT(view) textureLod(u_color, vec3(drawn.xy + gl_FragCoord.xy * one.xy * drawn.zw, float(view)), 0.0)
#define FAR_OFF(texel) (1.0 / (DEPTH_IN(texel) * 19.9995 + 0.0005)) /* how far the frame is there, along the view: 0.05 m to 2000 */
// The haze goes into the frame before that is smoothed over time (temporal.frag), so that where it ends at a thing is as smooth as the thing's edge; what moves about, as smoke does, would leave trails there.
#define LAID layout(location = 0) out vec4 o_color; /* with the smoke */ layout(location = 1) out vec4 o_haze
// In that picture it is what is added to the frame and how much of that it hides, for the frame's own color there (`behind`: FRAME_AT): so that whoever puts it on needs no more than that.
// (Of two that lie over each other each is mixed with the frame, not with the other.)
#define LAY(c, moves, behind) { const vec4 c_ = c; const bool own_ = one.w > 0.5 && !(moves); o_color = own_ ? vec4(0.0) : c_, o_haze = own_ ? one.w > 2.5 ? c_ : clamp(over_toned((behind).rgb, c_, one.w < 1.5), vec4(0.0), vec4(64.0, 64.0, 64.0, 1.0)) : vec4(0.0); }
