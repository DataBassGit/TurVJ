// @name Comic
// @type effect
// @prepare
// @param levels 2 8 4 Color levels
// @param outline 0 1 0.8 Outline
// @param thr 0.02 0.5 0.12 Edge thresh
// @param dots 0 1 0.5 Shadow midtone
// @param dotsz 3 14 6 Dot size (px)
// Comic book look: slightly boosted colours posterised to a few levels, black ink outlines where the brightness gradient (centre,
// right and up neighbour, 3 reads) exceeds the threshold, and a 45 degree halftone dot screen in the dark areas.
// Reciprocals and the pixel offset come from prepare(); per pixel only a handful of multiplies and no sqrt.
#ifdef TV_VERTEX

// k0 = 1 / thr, levels - 1, 1 / (levels - 1), 0.7071 / dotsz     k1.xy = 1.5 px in uv, k1.z = dotsz
void prepare()
{
    float lv = floor(levels + 0.5) - 1.0;
    k0 = vec4(1.0 / thr, lv, 1.0 / lv, 0.70710678 / dotsz);
    k1 = vec4(1.5 / u_res.x, 1.5 / u_res.y, dotsz, 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec3 wl = vec3(0.299, 0.587, 0.114);
    vec4 s = src(uv);
    float y0 = dot(s.rgb, wl);
    float y1 = dot(src(uv + vec2(k1.x, 0.0)).rgb, wl);
    float y2 = dot(src(uv + vec2(0.0, k1.y)).rgb, wl);
    float ed = clamp((abs(y0 - y1) + abs(y0 - y2) - thr) * k0.x, 0.0, 1.0);

    vec3 c = clamp(mix(vec3(y0), s.rgb, 1.25), 0.0, 1.0);
    vec3 col = floor(c * k0.y + 0.5) * k0.z;

    vec2 px = uv * u_res;
    vec2 f = fract(vec2(px.x + px.y, px.x - px.y) * k0.w) - 0.5;
    float r2 = clamp(0.55 - y0, 0.0, 1.0) * 1.1;
    float dm = clamp((r2 - dot(f, f)) * k1.z * 1.5, 0.0, 1.0) * dots;
    col *= 1.0 - 0.85 * dm;

    col = mix(col, vec3(0.02, 0.0, 0.04), ed * outline);
    return vec4(col, s.a);
}

#endif
