// @name Retro: halftone
// @type effect
// @prepare
// @param hmode 0 1 0 Pattern (dots/hatch)
// @param cell 2 12 4 Cell size
// @param ccol 0 2 1 Color (source/1 bit/ink)
// @param contrast 0.5 2.5 1.2 Contrast
// @param hue 0 1 0.6 Ink hue
// Print screens: halftone dots on a 45 degree grid whose size follows the darkness, or diagonal hatching that turns into
// cross-hatching in the dark parts. In the source's colours, black and white, or two inks. One texture read per pixel.

#ifdef TV_VERTEX

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// k0 = mode, cell size in pixels, 0.7071 / size, 0.7071 * size    k1 = dark ink, colour mode    k2 = light ink
void prepare()
{
    float sz = floor(cell + 0.5) * 1.5;
    k0 = vec4(floor(hmode + 0.5), sz, 0.70710678 / sz, 0.70710678 * sz);
    k1 = vec4(hsv2rgb(vec3(hue, 0.85, 0.4)), floor(ccol + 0.5));
    k2 = vec4(hsv2rgb(vec3(hue, 0.1, 0.97)), 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 px = uv * u_res;
    vec3 w = vec3(0.299, 0.587, 0.114);
    float sz = k0.y;
    vec2 r = vec2(px.x + px.y, px.y - px.x) * k0.z;
    vec4 s;
    float t;
    if (k0.x < 0.5)
    {
        // one colour per dot, read at the dot's centre; the 0.64 makes the covered area match the tone
        vec2 rc = floor(r) + 0.5;
        s = src(vec2(rc.x - rc.y, rc.x + rc.y) * k0.w / u_res);
        float y = dot(clamp((s.rgb - 0.5) * contrast + 0.5, 0.0, 1.0), w);
        float rad = 0.64 * sz * sqrt(1.0 - y);
        t = 1.0 - clamp(rad - length((r - rc) * sz) + 0.5, 0.0, 1.0);
    }
    else
    {
        s = src(uv);
        float dk = 1.0 - dot(clamp((s.rgb - 0.5) * contrast + 0.5, 0.0, 1.0), w);
        vec2 h = abs(fract(r) - 0.5);
        float i1 = clamp((dk * 0.5 - h.x) * sz + 0.5, 0.0, 1.0);
        float i2 = clamp((dk * 1.25 - 0.75 - h.y) * sz + 0.5, 0.0, 1.0) * step(0.6, dk);
        t = 1.0 - max(i1, i2);
    }
    vec3 res = vec3(t);
    if (k1.w < 0.5)
    {
        res = min(s.rgb / max(dot(s.rgb, w), 0.08), 1.0) * t;
    }
    else if (k1.w > 1.5)
    {
        res = mix(k1.rgb, k2.rgb, t);
    }
    return vec4(res, s.a);
}

#endif
