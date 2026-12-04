// @name Retro: char rain
// @type source
// @scale 0.5
// @filter nearest
// @prepare
// @param csz 6 24 12 Cell size
// @param speed 1 40 12 Speed
// @param tail 3 30 14 Trail length
// @param density 0.1 1 0.75 Density
// @param hue 0 1 0.36 Hue
// @param change 0 20 6 Char change
// Columns of falling glyph-like cells. Every column has its own speed, phase and on/off state (one noise read), every
// cell a 3x5 block pattern taken from the bits of one more noise read, re-rolled at the change rate. Bright head, tail
// that fades with the distance behind it. Two texture reads per pixel at half size, colours and the re-roll offset
// are worked out once per frame in prepare().

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

// k0 = tail colour   k1 = head colour   k2.xy = noise offset of the current glyph generation
void prepare()
{
    k0 = vec4(hsv2rgb(vec3(hue, 0.9, 1.0)), 1.0);
    k1 = vec4(mix(hsv2rgb(vec3(hue, 0.4, 1.0)), vec3(1.0), 0.6), 1.0);
    float tk = mod(floor(u_time * change), 61.0);
    k2 = vec4(tk * 13.0, tk * 29.0, 0.0, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 g = uv * u_res / csz;
    vec2 c = floor(g);
    vec2 loc = g - c;
    float rows = u_res.y / csz;
    float cyc = rows + tail;

    // Column: speed, phase, on/off.
    vec4 cn = noise((vec2(c.x, 3.0) + 0.5) / 256.0);
    float p = mod(u_time * speed * (0.45 + cn.x * 1.1) + cn.y * cyc, cyc);
    float dd = c.y - floor(rows - p);
    float inten = step(0.0, dd) * clamp(1.0 - dd / tail, 0.0, 1.0);
    inten *= inten;
    float head = step(-0.5, dd) * step(dd, 0.5);
    float act = step(cn.z, density);

    // Glyph: 15 bits from two channels of one read, cell split 3 wide, 5 high.
    vec4 gn = noise((c + k2.xy + 0.5) / 256.0);
    float sx = floor(loc.x * 4.0 - 0.5);
    float sy = floor(loc.y * 6.0 - 0.5);
    float ok = step(0.0, sx) * step(sx, 2.0) * step(0.0, sy) * step(sy, 4.0);
    float idx = clamp(sx + 3.0 * sy, 0.0, 14.0);
    float v = mix(gn.x, gn.y, step(8.0, idx));
    float bit = step(0.5, fract(v * exp2(mod(idx, 8.0))));

    float lit = bit * ok * act;
    vec3 col = mix(k0.rgb * inten, k1.rgb, head * act) * lit;
    col += k0.rgb * (0.05 * inten * act);
    return vec4(col, 1.0);
}

#endif
