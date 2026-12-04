// @name Retro: raster bars
// @type source
// @scale 0.25
// @filter nearest
// @param bars 1 8 6 Stripe count
// @param speed 0 4 1 Speed
// @param barw 0.02 0.2 0.07 Stripe width
// @param huesp 0 0.3 0.1 Color spread
// @param glyph 2 8 4 Font size
// @param pulse 0 1 0.5 Hit per beat
// Demo-scene copper bars bobbing in front of and behind each other, with a sine-wave scroller band of blocky random 5x7 glyphs.
// Two trig calls for all bars (each bar is a rotation of the previous one), one more for the scroller, two noise reads; half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// One 5x7 pseudo-letter (mirrored left/right so it looks letter-like): g = column 0..5 and row 0..6.
float glyphbit(vec2 g, float gid)
{
    if (g.x > 4.5 || g.x < -0.5 || g.y < -0.5 || g.y > 6.5)
    {
        return 0.0;
    }
    float mx = min(g.x, 4.0 - g.x);
    float r = noise((vec2(gid * 3.0 + mx, g.y) + vec2(0.5, 90.5)) / 256.0).r;
    return step(0.5, r);
}

vec4 render(vec2 uv)
{
    vec2 px = uv * u_res;
    float bt = 1.0 - fract(u_beat);
    float yv = (floor(px.y / 2.0) * 2.0 + 1.0) / u_res.y;
    vec3 col = vec3(0.02, 0.02, 0.08 + 0.1 * uv.y);
    col *= 0.85 + 0.15 * mod(floor(px.y / 2.0), 2.0);

    // Copper bars: bar i is bar i-1 rotated by 0.55 rad, so one sin and one cos serve all of them.
    float a0 = u_time * speed * 1.3;
    float s = sin(a0);
    float c = cos(a0);
    float bz = -2.0;
    float hw = barw * 0.5;
    for (int i = 0; i < 8; i++)
    {
        float fi = float(i);
        float yi = 0.5 + 0.3 * s;
        float d = abs(yv - yi) / hw;
        float lv = min(floor((1.0 - d) * 6.0) + 1.0, 6.0) / 6.0;
        float hitb = step(fi + 0.5, bars) * step(d, 1.0) * step(bz, c);
        vec3 bc = hsv2rgb(vec3(fract(fi * huesp + u_time * 0.05), 0.85, lv));
        bc = mix(bc, vec3(1.0), step(0.99, lv) * 0.7);
        col = mix(col, bc * (1.0 + pulse * 0.5 * bt), hitb);
        bz = mix(bz, c, hitb);
        float sn = s * 0.85252 + c * 0.52269;
        c = c * 0.85252 - s * 0.52269;
        s = sn;
    }

    // Scroller: blocks of `glyph` pixels, text moves left, each screen column bobs on a sine.
    float unit = glyph;
    float bx = floor(px.x / unit);
    float shb = floor(u_time * speed * 14.0);
    float cxs = bx + shb;
    float gid = floor(cxs / 6.0);
    float gx = cxs - gid * 6.0;
    float amp = max(floor(0.06 * u_res.y / unit), 1.0);
    float wave = floor(sin(bx * 0.22 + u_time * 2.5) * amp + 0.5);
    float baseRow = floor(u_res.y * 0.5 / unit) - 3.0;
    float rs = floor(px.y / unit) - baseRow;
    float ry = rs - wave;
    float inband = step(-amp - 1.5, rs) * step(rs, 7.0 + amp + 0.5);
    col = mix(col, col * 0.3, inband);

    float cx2 = cxs - 1.0;
    float gid2 = floor(cx2 / 6.0);
    float gx2 = cx2 - gid2 * 6.0;
    float shadow = glyphbit(vec2(gx2, ry + 1.0), gid2);
    float body = glyphbit(vec2(gx, ry), gid);
    col = mix(col, vec3(0.0), shadow * 0.8);
    vec3 gc = hsv2rgb(vec3(fract(0.6 + ry * 0.05 + u_time * 0.2), 0.6, 1.0));
    col = mix(col, gc, body);
    return vec4(min(col, vec3(1.0)), 1.0);
}
