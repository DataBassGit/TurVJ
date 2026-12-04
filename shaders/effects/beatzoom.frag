// @name Beat zoom
// @type effect
// @prepare
// @param zoom 0 1 0.5 Zoom
// @param shake 0 1 0.3 Shake
// @param div 0 2 0 Divide (every/2nd/4th beat)
// @param decay 0.5 8 3 Decay
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// A punch that kicks on every beat (or every 2nd or 4th) and decays exponentially: the picture is zoomed in about the centre and
// shifted by a random jolt that is different for every kick. Everything that depends on time is worked out once per frame in
// prepare() (one exp and one noise read there); per pixel only one multiply-add and one texture read.
#ifdef TV_VERTEX

// k0.x = sample scale (below 1 zooms in), k0.yz = jolt offset
void prepare()
{
    float dv = floor(div + 0.5);
    float n = dv < 0.5 ? 1.0 : (dv < 1.5 ? 2.0 : 4.0);
    float ph = fract(u_beat / n) * n;
    float e = exp(-ph * decay);
    float idx = mod(floor(u_beat / n), 128.0);
    vec4 r = noise((vec2(idx * 2.0, 0.0) + 0.5) / 256.0);
    vec2 sh = (r.rg - 0.5) * 2.0;
    k0 = vec4(1.0 - zoom * 0.3 * e, sh * (0.05 * shake * e), 0.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 c = vec2(0.5 + ctrx, 0.5 + ctry);
    return src((uv - c) * k0.x + c + k0.yz);
}

#endif
