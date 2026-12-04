/* xition_glsl.h - the transition mask shared by every final-pass fragment shader (GLSL ES 3.00 source as a string).
 *
 * A layer changing its content shows the INCOMING picture where tv_xmask(uv) is 1 and nothing of it where it is 0.
 * The outgoing picture is drawn with the negative mode and gets 1 - mask. The host shader must declare
 * `uniform float u_aspect;` (width / height of the composition) and `in vec2 uv;` BEFORE this text, and multiply the
 * alpha it writes by tv_xmask(uv). The block declares the two uniforms the engine sets on every draw:
 *   int   tv_xmode  0 = no mask (returns 1.0, the layer gain carries a plain crossfade as it always did),
 *                   k = the incoming picture of kind k (tv_xition in core/deck.h: 1 wipe, 2 wipev, 3 diagonal,
 *                       4 iris, 5 clock, 6 blinds, 7 checker, 8 dissolve, 9 blocks, 10 glitch),
 *                   -k = the outgoing picture of kind k (1 - mask)
 *   float tv_xprog  progress 0..1 (0: nothing of the incoming shown, 1: all of it)
 * Everything is named tv_x* so it cannot clash with a user shader. No sin(), no texture reads: a hash from fract
 * arithmetic, so the same text works in the built-in video shaders, which have no noise texture bound.
 * Original code; the numbers are tuned by eye on paper, not on a screen. */
#ifndef TV_XITION_GLSL_H
#define TV_XITION_GLSL_H

#define TV_XITION_GLSL                                                                                                 \
    "uniform int tv_xmode;\n"                                                                                          \
    "uniform float tv_xprog;\n" /* edge of width 2s sweeping p from fully hidden (t = 0) to fully shown (t = 1) over   \
                                   0..pmax */                                                                          \
    "float tv_xe(float p, float t, float pmax, float s){\n"                                                            \
    "  return smoothstep(-s, s, mix(-s, pmax + s, t) - p); }\n" /* a hash of a cell, 0..1, no sin */                   \
    "float tv_xh(vec2 c){\n"                                                                                           \
    "  vec2 q = fract(c * vec2(0.6180340, 0.4142136)) + 0.25;\n"                                                       \
    "  float h = fract(q.x * q.y * 93.7 + q.x * 17.3);\n"                                                              \
    "  h = fract(h * h * 43.1 + q.y * 29.7);\n"                                                                        \
    "  return fract(h * (q.x + q.y) * 57.3 + h * 3.1); }\n"                                                            \
    "float tv_xcore(int k, vec2 p, float t){\n"                                                                        \
    "  if (k == 1) return tv_xe(p.x, t, 1.0, 0.03);\n"                                                                 \
    "  if (k == 2) return tv_xe(1.0 - p.y, t, 1.0, 0.03);\n"                                                           \
    "  if (k == 3) return tv_xe((p.x + 1.0 - p.y) * 0.5, t, 1.0, 0.03);\n"                                             \
    "  if (k == 4) { vec2 d = (p - 0.5) * vec2(u_aspect, 1.0);\n"                                                      \
    "    return tv_xe(length(d), t, 0.5 * length(vec2(u_aspect, 1.0)), 0.03); }\n"                                     \
    "  if (k == 5) { vec2 d = (p - 0.5) * vec2(u_aspect, 1.0); float a = 0.0;\n"                                       \
    "    if (d.x >= 0.0 && d.y > 0.0) a = d.x / (d.x + d.y);\n"                                                        \
    "    else if (d.x > 0.0 && d.y <= 0.0) a = 1.0 - d.y / (d.x - d.y);\n"                                             \
    "    else if (d.x <= 0.0 && d.y < 0.0) a = 2.0 - d.x / (-d.x - d.y);\n"                                            \
    "    else if (d.x < 0.0 && d.y >= 0.0) a = 3.0 + d.y / (d.y - d.x);\n"                                             \
    "    return tv_xe(a, t, 4.0, 0.08); }\n"                                                                           \
    "  if (k == 6) return tv_xe(fract(p.x * 12.0), t, 1.0, 0.04);\n"                                                   \
    "  if (k == 7) { vec2 g = p * vec2(8.0, 4.5); vec2 c = floor(g);\n"                                                \
    "    float lt = clamp(t * 2.0 - mod(c.x + c.y, 2.0), 0.0, 1.0);\n"                                                 \
    "    return tv_xe(fract(g.x), lt, 1.0, 0.05); }\n"                                                                 \
    "  if (k == 8) return t > tv_xh(floor(p * vec2(u_aspect, 1.0) * 270.0)) ? 1.0 : 0.0;\n"                            \
    "  if (k == 9) { float h = tv_xh(floor(p * vec2(u_aspect, 1.0) * 16.875) + 7.0);\n"                                \
    "    return clamp((t * 1.25 - h) * 4.0, 0.0, 1.0); }\n"                                                            \
    "  if (k == 10) { float b = floor(p.y * 24.0); float d = t - (0.07 + 0.86 * tv_xh(vec2(b, 3.0)));\n"               \
    "    if (d >= 0.06) return 1.0;\n"                                                                                 \
    "    if (d <= -0.06) return 0.0;\n"                                                                                \
    "    return tv_xh(vec2(b, floor(t * 40.0) + 11.0)) > 0.5 ? 1.0 : 0.0; }\n"                                         \
    "  return 1.0; }\n"                                                                                                \
    "float tv_xmask(vec2 p){\n"                                                                                        \
    "  if (tv_xmode == 0) return 1.0;\n"                                                                               \
    "  float m = tv_xcore(abs(tv_xmode), p, clamp(tv_xprog, 0.0, 1.0));\n"                                             \
    "  return tv_xmode < 0 ? 1.0 - m : m; }\n"

#endif
