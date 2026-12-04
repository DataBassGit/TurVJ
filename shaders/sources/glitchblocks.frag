// @name Glitch blocks
// @type source
// @scale 0.5
// @filter nearest
// @prepare
// @param density 0.05 1 0.5 Density
// @param size 0.05 0.5 0.2 Size
// @param rate 0 12 0 Change per sec (0 = on hit)
// @param hue 0 1 0.9 Hue
// @param colour 0 1 0.7 Colorfulness
// @param lines 0 1 0.35 Line spacing
// Random coloured rectangles of mixed sizes on two grids, a coarse one with wide cells and a fine one with small cells
// shifted against it. Each cell reads noise once: whether it holds a block, how big the block is (it grows from the
// cell corner), its colour and brightness. The blocks re-roll on every beat, or at the chosen rate. Part of the blocks
// ("Řádkování") are filled with scan lines instead of flat. Black background. Two texture reads per pixel at half size
// with hard pixels; the re-roll offsets are prepared once per frame.

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

// k0.xy = noise offset of the coarse grid   k0.zw = noise offset of the fine grid
void prepare()
{
    float tc = rate < 0.5 ? floor(u_beat) : floor(u_time * rate);
    float tf = rate < 0.5 ? floor(u_beat * 2.0) : floor(u_time * rate * 1.7 + 0.5);
    tc = mod(tc, 53.0);
    tf = mod(tf, 47.0);
    k0 = vec4(tc * 23.0, tc * 37.0, tf * 41.0 + 100.0, tf * 17.0 + 60.0);
}

#else

// rgb = colour of the block in this cell, a = coverage of this pixel
vec4 blk(vec2 p, vec2 cs, vec2 off, float ls)
{
    vec2 g = p / cs;
    vec2 id = floor(g);
    vec2 f = g - id;
    vec4 n = noise((id + off + 0.5) / 256.0);
    float on = step(n.x, density);
    float lined = step(n.x / density, lines);
    float rect = step(f.x, 0.3 + 0.7 * n.z) * step(f.y, 0.3 + 0.7 * n.w);
    float cov = on * rect * mix(1.0, ls, lined);
    vec3 c = hsv2rgb(vec3(hue + (n.y - 0.5) * colour * 0.5, colour * 0.9, 0.45 + 0.55 * fract(n.y * 9.0)));
    return vec4(c, cov);
}

vec4 render(vec2 uv)
{
    vec2 p = uv * vec2(u_aspect, 1.0);
    float ls = step(2.0, mod(floor(uv.y * u_res.y), 4.0));
    vec4 a = blk(p, vec2(size * 2.6, size), k0.xy, ls);
    vec4 b = blk(p + vec2(0.37, 0.21), vec2(size * 0.9, size * 0.32), k0.zw, ls);
    vec3 col = mix(vec3(0.02), a.rgb, a.a);
    col = mix(col, b.rgb, b.a);
    return vec4(col, 1.0);
}

#endif
