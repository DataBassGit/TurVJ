// @name Retro: cave
// @type source
// @scale 0.5
// @filter nearest
// @param floors 2 7 5 Floor count
// @param speed 0 3 1 Speed
// @param palet 0 6 0 Palette
// @param guards 0 6 4 Guards
// @param blink 0 1 0.6 Flicker
// Single-screen platformer room on black: brick and conveyor floors, ladders, blinking pickups and up to six patrolling blob guards.
// Two noise reads per pixel plus a six-step arithmetic loop; a 256x192 room at half size is cheap.
vec4 rn4(vec2 tile)
{
    return noise((tile + 0.5) / 256.0);
}

vec3 attrcol(float n, float br, float sh)
{
    float m = n < 0.5 ? 0.0 : 1.0 + mod(n - 1.0 + sh, 7.0);
    vec3 c = vec3(mod(floor(m / 2.0), 2.0), floor(m / 4.0), mod(m, 2.0));
    return c * mix(0.78, 1.0, br);
}

vec3 brickc(vec2 l, vec3 b1, vec3 mort)
{
    float course = floor(l.y / 4.0);
    float jx = mod(l.x + 4.0 * course, 8.0);
    float ly4 = mod(l.y, 4.0);
    float mrt = max(step(ly4, 0.5), step(jx, 0.5));
    return mix(b1 * (1.0 + 0.18 * step(2.5, ly4)), mort, mrt);
}

// Horizontal extent in tiles of floor number k (the ground floor spans the whole room).
vec2 ext(vec4 d, float k)
{
    return k < 0.5 ? vec2(0.0, 31.0) : vec2(floor(d.b * 8.0), 24.0 + floor(d.a * 8.0));
}

// 8x8 blob guard: 0 = nothing, 1 = body, 2 = eye. fr picks one of two leg frames.
float guardpix(vec2 g, float fr, float eyes)
{
    if (g.x < -0.5 || g.x > 7.5 || g.y < -0.5 || g.y > 7.5)
    {
        return 0.0;
    }
    float x = g.x;
    float y = g.y;
    if (y < 0.5)
    {
        bool f0 = x < 1.5 || (x > 4.5 && x < 6.5);
        bool f1 = (x > 0.5 && x < 2.5) || (x > 3.5 && x < 5.5);
        return (fr < 0.5 ? f0 : f1) ? 1.0 : 0.0;
    }
    if (y > 6.5)
    {
        return (x > 2.5 && x < 3.5) ? 1.0 : 0.0;
    }
    if (y > 5.5)
    {
        return (x > 1.5 && x < 5.5) ? 1.0 : 0.0;
    }
    if (y > 4.5 || y < 1.5)
    {
        return (x > 0.5 && x < 6.5) ? 1.0 : 0.0;
    }
    if (abs(y - 3.0) < 0.5 && (abs(x - 2.0) < 0.5 || abs(x - 5.0) < 0.5))
    {
        return eyes > 0.5 ? 2.0 : 1.0;
    }
    return 1.0;
}

vec4 render(vec2 uv)
{
    float sh = floor(palet + 0.5);
    float ps = max(floor(u_res.y / 192.0), 1.0);
    vec2 pp = floor((uv * u_res - (u_res - vec2(256.0, 192.0) * ps) * 0.5) / ps);
    if (pp.x < 0.0 || pp.x > 255.5 || pp.y < 0.0 || pp.y > 191.5)
    {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    float nf = floor(floors + 0.5);
    float rs = floor(22.0 / (nf - 1.0));
    vec2 tl = floor(pp / 8.0);
    vec2 l = pp - tl * 8.0;
    float tx = tl.x;
    float ty = tl.y;

    // Band kb = the rows just above floor kb, up to and including the next floor row.
    float kb = floor((ty - 1.0) / rs);
    vec4 d0 = rn4(vec2(kb, 60.0));
    vec4 d1 = rn4(vec2(kb + 1.0, 60.0));
    vec2 e0 = ext(d0, kb);
    vec2 e1 = ext(d1, kb + 1.0);
    bool okb = kb > -0.5 && kb < nf - 0.5;
    bool hasLad = kb > -0.5 && kb + 1.0 < nf - 0.5;
    float lo = max(e0.x, e1.x);
    float hi = min(e0.y, e1.y);
    float lcol = lo + floor(d0.g * (hi - lo + 1.0));
    bool floorRow = abs(ty - (kb + 1.0) * rs) < 0.5 && kb + 1.0 < nf - 0.5 && tx > e1.x - 0.5 && tx < e1.y + 0.5;

    vec3 col = vec3(0.0);
    if (tx < 0.5 || tx > 30.5)
    {
        vec3 wc = attrcol(1.0, 0.0, sh);
        col = brickc(l, wc, wc * 0.35);
    }
    else if (hasLad && abs(tx - lcol) < 0.5)
    {
        float rail = step(abs(l.x - 1.0), 0.5) + step(abs(l.x - 6.0), 0.5);
        float rung = step(abs(mod(l.y, 4.0) - 1.0), 0.5) * step(1.0, l.x) * step(l.x, 6.0);
        col = attrcol(5.0, 1.0, sh) * min(rail + rung, 1.0);
    }
    else if (floorRow)
    {
        if (kb + 1.0 > 0.5 && d1.r > 0.55)
        {
            // Conveyor: moving chevrons in the upper half of the tile.
            float cdir = d1.g > 0.5 ? 1.0 : -1.0;
            float mv = floor(u_time * speed * 8.0) * cdir;
            float chev = step(mod(l.x + l.y + mv, 4.0), 1.5);
            vec3 cc = attrcol(6.0, 1.0, sh);
            col = l.y > 3.5 ? cc * mix(0.35, 1.0, chev) : cc * 0.25;
        }
        else
        {
            vec3 fc = attrcol(2.0, 0.0, sh);
            col = brickc(l, fc, fc * 0.3);
        }
    }

    if (okb)
    {
        // Pickup: a blinking diamond standing on the floor.
        float ic = e0.x + 1.0 + floor(d0.r * max(e0.y - e0.x - 1.0, 1.0));
        if (hasLad && abs(ic - lcol) < 0.5)
        {
            ic += 1.0;
        }
        float vis = 1.0 - blink * step(0.5, fract(u_time * 2.5));
        float dia = step(abs(tx - ic), 0.5) * step(abs(ty - (kb * rs + 1.0)), 0.5) * step(abs(l.x - 3.5) + abs(l.y - 3.5), 2.5);
        if (dia * vis > 0.5)
        {
            col = attrcol(1.0 + mod(floor(u_time * 6.0), 7.0), 1.0, 0.0);
        }

        // Guards: the ones assigned to this floor walk back and forth along it.
        float x0p = e0.x * 8.0;
        float wl = (e0.y - e0.x) * 8.0;
        for (int j = 0; j < 6; j++)
        {
            float fj = float(j);
            float on = step(fj + 0.5, guards) * (1.0 - step(0.5, abs(mod(fj, nf) - kb)));
            float fr = fract(u_time * speed * (0.16 + 0.1 * fract(fj * 0.618)) + fj * 0.37);
            float gxp = floor(x0p + wl * abs(fr * 2.0 - 1.0));
            vec2 gp = pp - vec2(gxp, (kb * rs + 1.0) * 8.0);
            float eyes = 1.0 - blink * step(0.85, fract(u_time * 0.6 + fj * 0.31));
            float gv = on * guardpix(gp, mod(floor(gxp / 2.0), 2.0), eyes);
            if (gv > 0.5)
            {
                col = gv > 1.5 ? vec3(1.0) : attrcol(1.0 + mod(fj * 2.0 + 2.0, 7.0), 1.0, sh);
            }
        }
    }
    return vec4(col, 1.0);
}
