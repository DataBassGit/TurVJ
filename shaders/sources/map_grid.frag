// @name Mapping: grid
// @type source
// @prepare
// @param cols 1 32 8 Columns
// @param rows 1 18 4 Rows
// @param linew 0.5 6 1.5 Line width
// @param pattern 0 3 0 Pattern (random / rows / columns / diagonal)
// @param fill 0.05 1 0.4 Fill
// @param hue 0 1 0.55 Hue
// Thin bright grid lines over black, for lining up a projection and outlining architecture, with cells that light up on
// the beat: 0 random cells (new ones on every beat, one noise read), 1 a row chase, 2 a column chase, 3 a diagonal chase.
// The chases step on the beat and leave a fading tail whose length is the fill. Flat, no perspective. The line width is
// in pixels. One texture read in the random pattern only; colours and the beat position are prepared once per frame.

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

// k0 = fill colour   k1 = line colour   k2 = chase position, noise offset, beat flash, pattern
// k3 = columns, rows, cell size in pixels (xy)
void prepare()
{
    k0 = vec4(hsv2rgb(vec3(hue, 0.85, 0.9)), 1.0);
    k1 = vec4(mix(hsv2rgb(vec3(hue, 0.3, 1.0)), vec3(1.0), 0.5), 1.0);
    float bp = floor(u_beat) + smoothstep(0.0, 0.3, fract(u_beat));
    k2 = vec4(bp, mod(floor(u_beat), 211.0) * 23.0, 1.0 - fract(u_beat), floor(pattern + 0.5));
    vec2 cr = vec2(floor(cols + 0.5), floor(rows + 0.5));
    k3 = vec4(cr, u_res / cr);
}

#else

vec4 render(vec2 uv)
{
    vec2 cr = k3.xy;
    vec2 g = uv * cr;
    vec2 id = floor(g);
    vec2 f = g - id;
    vec2 dpx = min(f, 1.0 - f) * k3.zw;
    float line = clamp(linew * 0.5 - min(dpx.x, dpx.y) + 0.5, 0.0, 1.0);

    float pt = k2.w;
    float lit;
    if (pt < 0.5)
    {
        float n = noise((id + vec2(k2.y, k2.y * 0.5) + 0.5) / 256.0).x;
        lit = step(1.0 - fill, n) * (0.35 + 0.65 * k2.z);
    }
    else
    {
        float pos = pt < 1.5 ? id.y : (pt < 2.5 ? id.x : id.x + id.y);
        float cnt = pt < 1.5 ? cr.y : (pt < 2.5 ? cr.x : cr.x + cr.y - 1.0);
        float q = mod(k2.x - pos, cnt);
        lit = clamp(1.0 - q / max(fill * cnt, 1.0), 0.0, 1.0);
    }

    vec3 col = k0.rgb * (0.04 + 0.8 * lit) * (1.0 - line);
    col += k1.rgb * line * (0.65 + 0.5 * lit);
    return vec4(col, 1.0);
}

#endif
