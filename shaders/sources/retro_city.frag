// @name Retro: city
// @type source
// @scale 0.25
// @filter nearest
// @param zoom 0.6 2 1 Zoom in
// @param scrl 0 4 1 Shift speed
// @param bdens 0 1 0.7 Building density
// @param dayn 0 1 0.6 Day / night
// @param palet 0 1 0 Palette
// Three-quarter top-down city map: a road grid, blocks of generic buildings with roofs and windows, moving cars, scrolling.
// Four noise reads per pixel (three building candidates and one window), no trig; half size with 3x3 pixel blocks.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 rn4(vec2 tile)
{
    return noise((tile + 0.5) / 256.0);
}

// A car travelling along a road: a is the coordinate along the road, b across it, cen the lane centre.
vec4 carat(float a, float b, float cen, float mv, float seed)
{
    float a2 = a - mv;
    float cl = floor(a2 / 28.0);
    float pos = a2 - cl * 28.0;
    float on = step(fract(cl * 0.618 + seed * 0.31), 0.5);
    float body = step(pos, 5.5) * step(abs(b - cen), 1.6) * on;
    float cr = fract(cl * 0.37 + seed * 0.13);
    return vec4(hsv2rgb(vec3(cr, 0.8, 0.95)), body);
}

vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / 3.0);
    vec2 vp = floor(uv * vres);
    float ts = floor(16.0 * zoom);
    float hk = floor(ts * 0.5);
    float m = 2.0;
    vec2 wp = vp + vec2(floor(u_time * scrl * 10.0), floor(u_time * scrl * 5.0));
    vec2 tc = floor(wp / ts);
    vec2 l = wp - tc * ts;

    // Buildings stick up towards the top of the screen, so the tile itself and the two tiles
    // below it (south) can cover this pixel; the southernmost one wins.
    float hit = 0.0;
    float hroof = 0.0;
    float hhh = 0.0;
    vec2 hl = vec2(0.0);
    vec2 ht = vec2(0.0);
    vec4 hr = vec4(0.0);
    for (int j = 0; j < 3; j++)
    {
        float dj = 2.0 - float(j);
        vec2 ct = vec2(tc.x, tc.y - dj);
        vec2 lj = vec2(l.x, l.y + dj * ts);
        float road = max(step(mod(ct.x, 4.0), 0.5), step(mod(ct.y, 4.0), 0.5));
        vec4 r = rn4(ct);
        float has = (1.0 - road) * step(r.r + 0.001, bdens);
        float hh = (1.0 + floor(r.g * 3.0)) * hk;
        float cov = has * step(m, lj.x) * step(lj.x, ts - m - 1.0) * step(m, lj.y) * step(lj.y, ts - m - 1.0 + hh) * (1.0 - hit);
        if (cov > 0.5)
        {
            hit = 1.0;
            hroof = step(m + hh, lj.y);
            hhh = hh;
            hl = lj;
            ht = ct;
            hr = r;
        }
    }

    vec3 nt = mix(vec3(1.0), vec3(0.4, 0.45, 0.7), dayn);
    vec3 col;
    if (hit > 0.5)
    {
        float hu = fract(palet + floor(hr.b * 5.0) * 0.08);
        float rw = ts - 2.0 * m;
        if (hroof > 0.5)
        {
            vec2 rl = vec2(hl.x - m, hl.y - m - hhh);
            col = hsv2rgb(vec3(hu, 0.3, 0.9));
            if (rl.x < 0.5 || rl.y < 0.5 || rl.x > rw - 1.5 || rl.y > rw - 1.5)
            {
                col *= 0.7;
            }
            if (rl.x > 1.5 && rl.x < 3.5 && rl.y > 1.5 && rl.y < 3.5)
            {
                col = vec3(0.55, 0.55, 0.6);
            }
            col *= nt;
        }
        else
        {
            vec2 wl = vec2(hl.x - m, hl.y - m);
            vec2 wc = floor(wl / 4.0);
            float mx = wl.x - wc.x * 4.0;
            float my = wl.y - wc.y * 4.0;
            float win = step(0.5, mx) * step(mx, 2.5) * step(0.5, my) * step(my, 2.5) * step(wc.x + 0.5, floor(rw / 4.0)) * step(0.5, wc.y);
            vec4 wr = noise((wc + ht * vec2(3.0, 7.0) + 0.5) / 256.0);
            float lit = step(wr.r, dayn * 0.9);
            float fl = step(0.93, wr.g) * step(0.5, fract(u_time * 1.3 + wr.b));
            lit = abs(lit - fl);
            vec3 wcol = mix(vec3(0.25, 0.4, 0.55) * nt, vec3(1.0, 0.85, 0.4), lit);
            col = mix(hsv2rgb(vec3(hu, 0.55, 0.62)) * nt, wcol, win);
        }
    }
    else
    {
        float rdx = step(mod(tc.x, 4.0), 0.5);
        float rdy = step(mod(tc.y, 4.0), 0.5);
        if (rdx + rdy > 0.5)
        {
            col = vec3(0.22, 0.22, 0.27);
            float tt = floor(u_time * 14.0);
            float hlf = ts * 0.5;
            if (rdx * rdy < 0.5)
            {
                if (rdy > 0.5)
                {
                    float dash = step(abs(l.y - hlf), 0.5) * step(mod(wp.x, 8.0), 3.5);
                    col = mix(col, vec3(0.8, 0.8, 0.5), dash);
                    vec4 c1 = carat(wp.x, l.y, hlf + 3.0, tt, tc.y);
                    vec4 c2 = carat(wp.x, l.y, hlf - 3.0, -tt, tc.y + 7.0);
                    col = mix(col, c1.rgb, c1.a);
                    col = mix(col, c2.rgb, c2.a);
                }
                else
                {
                    float dash = step(abs(l.x - hlf), 0.5) * step(mod(wp.y, 8.0), 3.5);
                    col = mix(col, vec3(0.8, 0.8, 0.5), dash);
                    vec4 c1 = carat(wp.y, l.x, hlf + 3.0, tt, tc.x);
                    vec4 c2 = carat(wp.y, l.x, hlf - 3.0, -tt, tc.x + 7.0);
                    col = mix(col, c1.rgb, c1.a);
                    col = mix(col, c2.rgb, c2.a);
                }
            }
        }
        else
        {
            col = vec3(0.28, 0.58, 0.28) * (1.0 - 0.08 * mod(wp.x + wp.y, 2.0));
        }
        col *= nt;
    }
    col = floor(clamp(col, 0.0, 1.0) * 7.0 + 0.5) / 7.0;
    return vec4(col, 1.0);
}
