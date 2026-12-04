// @name Mapping: stairs
// @type source
// @scale 0.5
// @filter nearest
// @prepare
// @param size 0.04 0.3 0.1 Size
// @param angle 0 3 0 Angle (4 dirs)
// @param steps 2 8 5 Color count
// @param hue 0 1 0.6 Hue
// @param spread 0 1 0.6 Color spread
// @param speed -4 4 1 Shift per hit
// Staircase / parquet illusion: the screen is cut into square tiles, a tile's colour number is a whole-number combination
// of its column and row (1,1 or 2,1 or 1,2 or 1,-1 for the four angles), so equal colours line up in diagonal bands with
// stepped edges. Flat colours, a lighter top edge and a darker left edge on every tile, every other tile a little
// darker, and on each beat the colours move on by "Posun na úder" places. Per pixel only floor() and a few multiplications.
// No texture reads; half size with hard pixels.

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

// k0 = column factor, row factor, number of colours, shift of the colours
void prepare()
{
    float ang = floor(angle + 0.5);
    vec2 ab = ang < 0.5 ? vec2(1.0, 1.0) : (ang < 1.5 ? vec2(2.0, 1.0) : (ang < 2.5 ? vec2(1.0, 2.0) : vec2(1.0, -1.0)));
    k0 = vec4(ab, floor(steps + 0.5), floor(u_beat * speed));
}

#else

vec4 render(vec2 uv)
{
    vec2 p = uv * vec2(u_aspect, 1.0) / size;
    vec2 c = floor(p);
    vec2 f = p - c;
    float m = mod(c.x * k0.x + c.y * k0.y + k0.w, k0.z);
    float alt = fract((c.x + c.y) * 0.5) * 2.0;

    vec3 col = hsv2rgb(vec3(hue + spread * m / k0.z, 0.8, 0.95 - 0.2 * alt));
    col *= 1.0 + 0.18 * step(0.88, f.y) - 0.22 * step(f.x, 0.08);
    return vec4(col, 1.0);
}

#endif
