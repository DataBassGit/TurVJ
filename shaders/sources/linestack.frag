// @name Line waves
// @type source
// @scale 0.5
// @prepare
// @param lines 8 60 30 Line count
// @param amp 0 1 0.6 Wave height
// @param speed -3 3 1 Speed
// @param width 0.1 1 0.45 Thickness
// @param hue 0 1 0.5 Hue
// A stack of horizontal lines (the top one is drawn first), each pushed up by a bump that travels along it, with a little
// noise roughness, calm towards the left and right edges. Lower lines hide the ones behind them: the fill under every
// line is the background colour. A pixel only looks at the three nearest lines, in an unrolled loop, because the bump
// is at most a bit under two line spacings tall. Three texture reads per pixel at half size; colours in prepare().

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

// k0 = colour of the top line   k1 = colour of the bottom line
void prepare()
{
    k0 = vec4(hsv2rgb(vec3(hue, 0.55, 0.95)), 1.0);
    k1 = vec4(hsv2rgb(vec3(hue + 0.2, 0.8, 1.0)), 1.0);
}

#else

vec4 render(vec2 uv)
{
    float cnt = floor(lines + 0.5);
    float sp = 0.78 / (cnt - 1.0);
    float top = 0.9;
    float x = uv.x;
    float y = uv.y;
    float ph = 1.0 / u_res.y;
    float w = max(width * sp * 0.5, 0.7 * ph);
    float hmax = amp * 1.9 * sp * 4.0 * x * (1.0 - x);
    float f0 = floor((top - y) / sp);
    float tt = u_time * speed;

    vec3 bg = vec3(0.015, 0.015, 0.03);
    vec3 col = bg;
    for (int k = 0; k < 3; k++)
    {
        float fi = f0 + float(k);
        float valid = step(0.0, fi) * step(fi, cnt - 1.0);
        float fc = max(fi, 0.0);
        float d = (x - (fract(tt * 0.12 + fc * 0.037) * 1.5 - 0.25)) * 6.0;
        float b = max(1.0 - d * d, 0.0);
        b *= b;
        float rg = noise(vec2(x * 60.0 + tt * 25.0, fc * 5.0 + 0.5) / 256.0).x;
        float ht = min(b * (0.55 + 0.9 * rg) + 0.18 * rg, 1.0);
        float yk = top - fc * sp + hmax * ht;
        float fill = clamp((yk - y) / ph + 0.5, 0.0, 1.0) * valid;
        float sk = clamp((w - abs(y - yk)) / ph + 0.5, 0.0, 1.0) * valid;
        col = mix(col, bg, fill);
        col = mix(col, mix(k0.rgb, k1.rgb, fc / (cnt - 1.0)), sk);
    }
    return vec4(col, 1.0);
}

#endif
