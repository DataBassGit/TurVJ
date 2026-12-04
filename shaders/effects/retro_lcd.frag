// @name Retro: LCD
// @type effect
// @prepare
// @param cell 2 8 4 Cell size
// @param palette 0 4 0 Palette (green/gray/red/amber/source)
// @param ghost 0 0.85 0.5 Afterglow
// @param grid 0 1 0.6 Grid
// @param contrast 0.5 2 1.2 Contrast
// Handheld LCD: a grid of big pixels with dark gaps, four tones of a chosen palette (or four levels per channel of the source),
// a slight diagonal shading inside every cell (darker toward the top left, stronger in dark tones) and ghosting from prev().
// Caveat: prev() is the whole previous composition, not only this layer, so the ghost also carries whatever other layers drew.
// Two texture reads (picture, previous frame). Palette colours, the palette axis and cell scales are worked out once per frame.

#ifdef TV_VERTEX

// k0 = dark tone, cell size    k1 = light tone, 1 / cell size    k2 = palette axis / its length squared, 1 = use the source colours
// k3 = cell size in uv units (xy), half gap in pixels
void prepare()
{
    float cs = floor(cell + 0.5);
    float pm = floor(palette + 0.5);
    vec3 dk = vec3(0.06, 0.22, 0.06);
    vec3 lt = vec3(0.61, 0.74, 0.06);
    if (pm > 3.5)
    {
        dk = vec3(0.0);
        lt = vec3(1.0);
    }
    else if (pm > 2.5)
    {
        dk = vec3(0.15, 0.06, 0.0);
        lt = vec3(1.0, 0.69, 0.1);
    }
    else if (pm > 1.5)
    {
        dk = vec3(0.12, 0.0, 0.0);
        lt = vec3(1.0, 0.1, 0.1);
    }
    else if (pm > 0.5)
    {
        dk = vec3(0.15, 0.16, 0.14);
        lt = vec3(0.77, 0.78, 0.7);
    }
    vec3 ax = lt - dk;
    k0 = vec4(dk, cs);
    k1 = vec4(lt, 1.0 / cs);
    k2 = vec4(ax / dot(ax, ax), step(3.5, pm));
    k3 = vec4(cs / u_res, grid * (0.35 + 0.1 * cs), 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 g = uv * u_res * k1.w;
    vec2 cc = floor(g);
    vec2 q = (cc + 0.5) * k3.xy;
    vec4 s = src(q);
    vec3 pv = prev(q).rgb;
    vec3 c = clamp((s.rgb - 0.5) * contrast + 0.5, 0.0, 1.0);
    float l = dot(c, vec3(0.299, 0.587, 0.114));

    vec3 col;
    if (k2.w > 0.5)
    {
        vec3 cg = mix(c, pv, ghost);
        col = floor(clamp(cg, 0.0, 0.999) * 4.0) * 0.33333334;
    }
    else
    {
        // The previous frame's tone is found by projecting its colour onto the palette axis.
        float vp = clamp(dot(pv - k0.rgb, k2.xyz), 0.0, 1.0);
        float lg = mix(l, vp, ghost);
        col = mix(k0.rgb, k1.rgb, floor(clamp(lg, 0.0, 0.999) * 4.0) * 0.33333334);
    }

    // Position inside the cell: diagonal shading and the pixel grid.
    vec2 lp = g - cc;
    col *= 1.0 - 0.15 * (1.0 - l) * (1.0 - lp.x + lp.y);
    float ep = min(min(lp.x, 1.0 - lp.x), min(lp.y, 1.0 - lp.y)) * k0.w;
    float m = clamp(ep - k3.z + 0.2, 0.0, 1.0);
    col *= 1.0 - grid * (1.0 - m);
    return vec4(clamp(col, 0.0, 1.0), s.a);
}

#endif
