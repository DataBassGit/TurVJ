// @name Retro: console palettes
// @type effect
// @prepare
// @param pal 0 4 0 Palette (LCD/red/CGA/sepia/8 color)
// @param pixsz 1 8 3 Pixel size
// @param dither 0 1 0.6 Spread
// @param contrast 0.5 2 1.2 Contrast
// Brightness mapped through a small fixed palette with a 2x2 ordered dither on big pixels: 0 grey pocket LCD, 1 red and black,
// 2 CGA-like black / cyan / magenta / white, 3 brown sepia (4 shades each), 4 an 8-colour home computer (every channel on or off,
// brighter in light areas). The ramps are chosen once per frame in prepare() and stored as a base colour plus three steps, so
// the pixel shader needs no arrays: base + step(0.5, v) * d1 + step(1.5, v) * d2 + step(2.5, v) * d3. One texture read.
#ifdef TV_VERTEX

// k0 = base colour (alpha: 1 = 8-colour mode), k1..k3 = colour steps     k4 = resolution / pixsz, pixsz / resolution
void prepare()
{
    float pn = floor(pal + 0.5);
    vec3 c0 = vec3(0.07, 0.08, 0.07);
    vec3 c1 = vec3(0.35, 0.37, 0.33);
    vec3 c2 = vec3(0.62, 0.65, 0.58);
    vec3 c3 = vec3(0.88, 0.90, 0.82);
    if (pn > 0.5)
    {
        c0 = vec3(0.04, 0.0, 0.0);
        c1 = vec3(0.35, 0.0, 0.02);
        c2 = vec3(0.7, 0.02, 0.04);
        c3 = vec3(1.0, 0.2, 0.15);
    }
    if (pn > 1.5)
    {
        c0 = vec3(0.0, 0.0, 0.0);
        c1 = vec3(0.0, 1.0, 1.0);
        c2 = vec3(1.0, 0.0, 1.0);
        c3 = vec3(1.0, 1.0, 1.0);
    }
    if (pn > 2.5)
    {
        c0 = vec3(0.1, 0.06, 0.04);
        c1 = vec3(0.4, 0.27, 0.17);
        c2 = vec3(0.7, 0.55, 0.38);
        c3 = vec3(0.96, 0.88, 0.7);
    }
    k0 = vec4(c0, pn > 3.5 ? 1.0 : 0.0);
    k1 = vec4(c1 - c0, 0.0);
    k2 = vec4(c2 - c1, 0.0);
    k3 = vec4(c3 - c2, 0.0);
    float ps = floor(pixsz + 0.5);
    k4 = vec4(u_res / ps, ps / u_res);
}

#else

vec4 render(vec2 uv)
{
    vec2 cell = floor(uv * k4.xy);
    vec4 s = src((cell + 0.5) * k4.zw);
    vec2 m = mod(cell, 2.0);
    float b = m.x * 2.0 + m.y * 3.0 - 4.0 * m.x * m.y;
    float th = (b * 0.25 - 0.375) * 1.3333 * dither;
    float y = (dot(s.rgb, vec3(0.299, 0.587, 0.114)) - 0.5) * contrast + 0.5;
    vec3 col;
    if (k0.a > 0.5)
    {
        vec3 c = (s.rgb - 0.5) * contrast + 0.5;
        col = step(vec3(0.5), c + th) * (0.78 + 0.22 * step(0.55, y));
    }
    else
    {
        float v = clamp(floor(y * 3.0 + 0.5 + th), 0.0, 3.0);
        col = k0.rgb + step(0.5, v) * k1.rgb + step(1.5, v) * k2.rgb + step(2.5, v) * k3.rgb;
    }
    return vec4(col, s.a);
}

#endif
