// @name Retro: dither
// @type effect
// @prepare
// @param dmode 0 1 0 Dither (Bayer/noise)
// @param cell 1 8 2 Cell size
// @param levels 2 8 2 Levels
// @param ccol 0 2 1 Color (source/1 bit/ink)
// @param contrast 0.5 2.5 1.2 Contrast
// @param hue 0 1 0.6 Ink hue
// Ordered dither: Bayer 8x8 or interleaved gradient noise, in the source's colours, in black and white or in two inks.
// One texture read per pixel. The Bayer threshold is built from three nested 2x2 steps in plain float arithmetic (all
// scalings are powers of two, so it is exact), no integer or bit operations. Ink colours and reciprocals are worked out
// once per frame in prepare(). Halftone dots and hatching are a shader of their own (retro_halftone): together in one
// file they cost twice as much on the Mali-G31, branches or not.

#ifdef TV_VERTEX

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// k0 = mode, 1 / cell size, levels - 1, 1 / (levels - 1)    k1 = dark ink, colour mode    k2 = light ink
// k3 = cell size in uv units (xy)
void prepare()
{
    float cs = floor(cell + 0.5);
    float lv = floor(levels + 0.5) - 1.0;
    k0 = vec4(floor(dmode + 0.5), 1.0 / cs, lv, 1.0 / lv);
    k1 = vec4(hsv2rgb(vec3(hue, 0.85, 0.4)), floor(ccol + 0.5));
    k2 = vec4(hsv2rgb(vec3(hue, 0.1, 0.97)), 0.0);
    k3 = vec4(cs / u_res, 0.0, 0.0);
}

#else

// 2x2 Bayer step: f is (0 or 0.5, 0 or 0.5), the result 0, 0.5, 0.75, 0.25 (the matrix 0 2 / 3 1 over four).
float b2(vec2 f)
{
    return fract(f.x + 3.0 * f.y * f.y);
}

vec4 render(vec2 uv)
{
    vec2 cc = floor(uv * u_res * k0.y);
    vec4 s = src((cc + 0.5) * k3.xy);
    float thr;
    if (k0.x < 0.5)
    {
        // 8x8 Bayer threshold 0..1, finest step weighs most
        thr = b2(fract(cc * 0.5)) + 0.25 * b2(fract(floor(cc * 0.5) * 0.5)) + 0.0625 * b2(fract(floor(cc * 0.25) * 0.5)) + 0.0078125;
    }
    else
    {
        thr = fract(52.9829189 * fract(dot(cc, vec2(0.06711056, 0.00583715))));
    }
    vec3 c = clamp((s.rgb - 0.5) * contrast + 0.5, 0.0, 1.0);
    vec3 res = floor(c * k0.z + thr) * k0.w;
    if (k1.w > 0.5)
    {
        float t = floor(dot(c, vec3(0.299, 0.587, 0.114)) * k0.z + thr) * k0.w;
        res = k1.w < 1.5 ? vec3(t) : mix(k1.rgb, k2.rgb, t);
    }
    return vec4(res, s.a);
}

#endif
