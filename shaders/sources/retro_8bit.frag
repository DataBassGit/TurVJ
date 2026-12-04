// @name Retro: 8-bit computer
// @type source
// @scale 0.5
// @param stripw 1 32 8 Stripe thickness
// @param stripsp 0 6 1.5 Stripe speed
// @param dens 0 1 0.7 Pattern density
// @param palsh 0 6 0 Palette shift
// @param flash 0 1 0.3 Cell flicker
// 8-bit home computer screen: loading stripes in the border, a 32x24 grid of 8x8 cells with two colours each from a 15-colour palette, flashing cells.
// Two noise reads and plain arithmetic per pixel, so half size is plenty.
vec3 attrcol(float n, float br, float sh)
{
    float m = n < 0.5 ? 0.0 : 1.0 + mod(n - 1.0 + sh, 7.0);
    vec3 c = vec3(mod(floor(m / 2.0), 2.0), floor(m / 4.0), mod(m, 2.0));
    return c * mix(0.78, 1.0, br);
}

float bitat(float pat, vec2 p)
{
    float x = p.x;
    float y = p.y;
    if (pat < 0.5)
    {
        return mod(x + y, 2.0);
    }
    if (pat < 1.5)
    {
        return step(mod(y, 4.0), 1.5);
    }
    if (pat < 2.5)
    {
        return step(mod(x + y, 4.0), 1.5);
    }
    if (pat < 3.5)
    {
        return min(step(abs(x - 3.5), 1.0) + step(abs(y - 3.5), 1.0), 1.0);
    }
    if (pat < 4.5)
    {
        return step(min(min(x, 7.0 - x), min(y, 7.0 - y)), 0.5);
    }
    return step(mod(x, 2.0), 0.5) * step(mod(y, 2.0), 0.5);
}

vec4 render(vec2 uv)
{
    float sh = floor(palsh + 0.5);
    float ps = max(floor(u_res.y * 0.8 / 192.0), 1.0);
    vec2 pp = floor((uv * u_res - (u_res - vec2(256.0, 192.0) * ps) * 0.5) / ps);
    vec3 col;
    if (pp.x >= 0.0 && pp.x < 256.0 && pp.y >= 0.0 && pp.y < 192.0)
    {
        // Paper: attribute cells, rows scroll slowly upwards through the random pattern.
        pp.y = 191.0 - pp.y;
        vec2 cell = floor(pp / 8.0);
        vec2 lp = pp - cell * 8.0;
        cell.y += floor(u_time * 1.2);
        vec4 r = noise((cell + 0.5) / 256.0);
        vec4 f = noise((cell + vec2(37.0, 11.0) + 0.5) / 256.0);
        float id = floor(r.b * 12.0);
        float br = mod(id, 2.0);
        float pat = floor(id / 2.0);
        float ink = floor(r.r * 8.0);
        float pap = floor(r.g * 8.0);
        if (abs(ink - pap) < 0.5)
        {
            ink = mod(ink + 3.0, 8.0);
        }
        float act = step(r.a, dens);
        float bit = act * bitat(pat, lp);
        float fl = step(f.r, flash * 0.6) * step(0.5, fract(u_beat * 0.5));
        bit = abs(bit - fl);
        col = attrcol(mix(pap, ink, bit), br, sh);
    }
    else
    {
        // Border: thin red/cyan pilot stripes alternating with random yellow/blue data stripes.
        float ys = floor(uv.y * u_res.y);
        float off = floor(u_time * stripsp * 60.0) + floor(u_beat) * 5.0;
        float bnd = floor((ys + off) / stripw);
        float phs = step(0.5, fract(u_time * 0.15));
        float rr = noise(vec2(bnd + 0.5, floor(u_time * 24.0) + 0.5) / 256.0).r;
        float pil = mod(bnd, 2.0) < 0.5 ? 2.0 : 5.0;
        float dat = rr < 0.5 ? 6.0 : 1.0;
        col = attrcol(mix(pil, dat, phs), 1.0, sh);
    }
    return vec4(col, 1.0);
}
