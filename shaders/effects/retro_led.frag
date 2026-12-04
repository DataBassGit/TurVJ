// @name Retro: LED panel
// @type effect
// @prepare
// @param pitch 4 16 8 Pitch
// @param dotsz 0.3 1 0.75 Dot size
// @param lmode 0 3 0 Mode (RGB bright/RGB size/color bright/color size)
// @param hue 0 1 0.08 Color
// @param glow 0 1 0.5 Glow
// LED display: one round dot per cell, coloured from a single read at the cell centre. Brightness is either the dot's intensity or its
// radius, colours are the source RGB or one chosen hue, and a soft glow fills the gap between dots. One texture read, one length.
// The tone to radius curve uses l * (2 - l) instead of a square root. Mode flags, the hue colour and all per-cell scales are worked
// out once per frame in prepare(); the mode is a uniform branch.

#ifdef TV_VERTEX

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// k0 = pitch, 1 / pitch, 1 = size modes, 1 = chosen hue    k1 = hue colour, dot radius in pixels
// k2 = glow strength, 2 / pitch, pitch in uv units (zw)
void prepare()
{
    float pc = floor(pitch + 0.5);
    float md = floor(lmode + 0.5);
    k0 = vec4(pc, 1.0 / pc, mod(md, 2.0), step(1.5, md));
    k1 = vec4(hsv2rgb(vec3(hue, 0.9, 1.0)), 0.5 * pc * dotsz);
    k2 = vec4(0.5 * glow, 2.0 / pc, pc / u_res);
}

#else

vec4 render(vec2 uv)
{
    vec2 g = uv * u_res * k0.y;
    vec2 cc = floor(g);
    vec2 lp = (g - cc - 0.5) * k0.x;
    vec4 s = src((cc + 0.5) * k2.zw);
    float l = clamp(dot(s.rgb, vec3(0.299, 0.587, 0.114)), 0.0, 1.0);

    // Intensity modes keep the colour dim or bright; radius modes use the full colour and let the size carry the tone.
    vec3 colr;
    float rmul = 1.0;
    float lk = 1.0;
    if (k0.z > 0.5)
    {
        rmul = l * (2.0 - l);
        lk = l;
        if (k0.w > 0.5)
        {
            colr = k1.rgb;
        }
        else
        {
            colr = clamp(s.rgb / max(max(s.r, max(s.g, s.b)), 0.05), 0.0, 1.0);
        }
    }
    else
    {
        if (k0.w > 0.5)
        {
            colr = k1.rgb * min(l * 1.2, 1.0);
        }
        else
        {
            colr = s.rgb;
        }
    }

    float d = length(lp);
    float dm = clamp(k1.w * rmul - d + 0.5, 0.0, 1.0);
    float off = clamp(k1.w - d + 0.5, 0.0, 1.0);
    float gl = clamp(1.0 - d * k2.y, 0.0, 1.0);

    vec3 col = colr * (dm + lk * gl * gl * k2.x) + vec3(0.04 * off);
    return vec4(clamp(col, 0.0, 1.0), s.a);
}

#endif
