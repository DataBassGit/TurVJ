// @name Retro: attributes
// @type effect
// @param lowh 96 288 192 Picture rows
// @param thr 0.1 0.9 0.5 Color thresh
// @param bmode 0 2 2 Bright (norm/high/auto)
// @param amount 0 1 1 Degree
// 8-bit attribute clash: the picture is cut into 8x8-pixel cells of a low-resolution screen and each cell may only use two colours from a bright palette.
// Three texture reads (cell centre, one offset sample, the pixel itself) and plain arithmetic per pixel.
vec4 render(vec2 uv)
{
    vec2 lr = vec2(floor(lowh * u_aspect + 0.5), lowh);
    vec2 lp = floor(uv * lr);
    vec2 cell = floor(lp / 8.0);
    vec2 cuv = (cell * 8.0 + 4.0) / lr;
    vec2 puv = (lp + 0.5) / lr;
    vec4 ca = src(cuv);
    vec4 cb = src(cuv + vec2(2.5, -2.5) / lr);
    vec4 cp = src(puv);
    vec3 lw = vec3(0.299, 0.587, 0.114);
    float ya = dot(ca.rgb, lw);
    float yb = dot(cb.rgb, lw);
    float yp = dot(cp.rgb, lw);

    // One brightness bit per cell, shared by both of its colours.
    float md = floor(bmode + 0.5);
    float br = md < 0.5 ? 0.0 : (md < 1.5 ? 1.0 : step(0.5, 0.5 * (ya + yb)));
    float lev = mix(0.78, 1.0, br);
    vec3 qa = step(vec3(thr), ca.rgb) * lev;
    vec3 qb = step(vec3(thr), cb.rgb) * lev;

    // The lighter sample becomes ink, the darker paper; the pixel picks by its luma against their midpoint.
    vec3 ink = ya > yb ? qa : qb;
    vec3 paper = ya > yb ? qb : qa;
    float mid = 0.5 * (ya + yb);
    vec3 res = mix(paper, ink, step(mid, yp));
    return vec4(mix(cp.rgb, res, amount), cp.a);
}
