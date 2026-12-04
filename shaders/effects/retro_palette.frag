// @name Retro: palette
// @type effect
// @param pixsz 1 16 4 Pixel size
// @param levels 2 8 3 Colors/channel
// @param dith 0 1 0.7 Spread
// @param pmode 0 2 0 Mode (RGB/green/amber)
// @param gain 0.5 2 1 Bright
// Big-pixel palette reduction with a 4x4 Bayer ordered dither: RGB levels, a 4-shade green handheld screen, or a warm amber monochrome.
// One texture read and plain arithmetic per pixel (the Bayer matrix is computed from bits, no arrays).
float bayer4(vec2 p)
{
    float x0 = mod(p.x, 2.0);
    float y0 = mod(p.y, 2.0);
    float x1 = mod(floor(p.x * 0.5), 2.0);
    float y1 = mod(floor(p.y * 0.5), 2.0);
    return (8.0 * abs(x0 - y0) + 4.0 * y0 + 2.0 * abs(x1 - y1) + y1) / 16.0;
}

vec4 render(vec2 uv)
{
    vec2 cell = floor(uv * u_res / pixsz);
    vec2 q = (cell + 0.5) * pixsz / u_res;
    vec4 s = src(q);
    float th = (bayer4(cell) + 0.5 / 16.0 - 0.5) * dith;
    vec3 c = clamp(s.rgb * gain, 0.0, 1.0);
    float lv = floor(levels + 0.5) - 1.0;
    float md = floor(pmode + 0.5);
    vec3 outc;
    if (md < 0.5)
    {
        outc = floor(c * lv + 0.5 + th) / lv;
    }
    else
    {
        float y = dot(c, vec3(0.299, 0.587, 0.114));
        if (md < 1.5)
        {
            float idx = clamp(floor(y * 3.0 + 0.5 + th), 0.0, 3.0);
            if (idx < 0.5)
            {
                outc = vec3(0.059, 0.22, 0.059);
            }
            else if (idx < 1.5)
            {
                outc = vec3(0.188, 0.384, 0.188);
            }
            else if (idx < 2.5)
            {
                outc = vec3(0.545, 0.675, 0.059);
            }
            else
            {
                outc = vec3(0.608, 0.737, 0.059);
            }
        }
        else
        {
            float v = clamp(floor(y * lv + 0.5 + th), 0.0, lv) / lv;
            outc = vec3(1.0, 0.69, 0.1) * v;
        }
    }
    return vec4(clamp(outc, 0.0, 1.0), s.a);
}
