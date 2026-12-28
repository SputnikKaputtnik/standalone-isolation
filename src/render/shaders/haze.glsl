// What the shaders of the haze are told (src/render/haze.cpp): balls of fog, and beams of light in dusty air.
const int MOST = 64; // of one kind at a time (kMostAtOnce)
#define VIEWS layout(set = 1, binding = 1) uniform Views { mat4 view_proj[2]; vec4 eyes[2]; /* 0's w: the exposure */ }
#define FRAME layout(set = 3, binding = 0) uniform Frame { vec4 drawn, one; } /* where in it the frame was drawn: top left, size; one over the picture's size; z: 1: it is a picture of the depths alone, in red; w: 1: the haze has a picture of its own */
#define DEPTH_IN(t) (one.z > 0.5 ? (t).r : (t).a)
#define BEHIND(view) (1.0 / (DEPTH_IN(textureLod(u_color, vec3(drawn.xy + gl_FragCoord.xy * one.xy * drawn.zw, float(view)), 0.0)) * 19.9995 + 0.0005)) /* how far the frame is there, along the view: 0.05 m to 2000 */
// The haze goes into the frame before that is smoothed over time (temporal.frag), so that where it ends at a thing is as smooth as the thing's edge; what moves about, as smoke does, would leave trails there.
#define LAID layout(location = 0) out vec4 o_color; /* with the smoke */ layout(location = 1) out vec4 o_haze
#define LAY(c, moves) { const vec4 c_ = c; const bool own_ = one.w > 0.5 && !(moves); o_color = own_ ? vec4(0.0) : c_, o_haze = own_ ? c_ : vec4(0.0); }
