// @name Retro: expedition
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 3 1 Speed
// @param hue 0 1 0 Palette
// @param pixsz 1 2 1 Pixel size
// @param npcn 0 4 4 Character count
// @param scrdur 10 60 20 Screen length
// @param pulse 0 1 0.6 Hit
// @param daynight 0 1 0 Day / night
// Top-down 8-bit adventure screen: noise tile map with a guaranteed cross of paths, a hero walking the paths, four little NPCs, shimmering water and a flickering torch; a new map slides in every few seconds.
// Four noise reads per pixel (two for the screen layout, two for the tile), no trig, sprites only evaluated inside their 8x8 boxes; quarter size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Palette colour with the global hue shift hs.
vec3 pal(float h, float s, float v, float hs)
{
    return hsv2rgb(vec3(fract(h + hs), s, v));
}

// Triangle wave 0..1..0 with period 1.
float tri(float a)
{
    return abs(2.0 * fract(a) - 1.0);
}

// Person sprite, 8x8, pixel (x0, y) with y = 0 at the feet. dir: 0 down, 1 up, 2 right, 3 left. fr: walk frame 0 or 1.
// Codes: 0 none, 1 hair, 2 skin, 3 eye, 4 tunic, 5 boots, 6 belt.
float heropix(float x0, float y, float dir, float fr)
{
    float x = dir > 2.5 ? 7.0 - x0 : x0;
    bool side = dir > 1.5;
    bool back = dir > 0.5 && dir < 1.5;
    if (y < 0.5)
    {
        if (side)
        {
            bool f0 = fr < 0.5;
            return ((f0 && ((x > 1.5 && x < 2.5) || (x > 4.5 && x < 5.5))) || (!f0 && x > 2.5 && x < 4.5)) ? 5.0 : 0.0;
        }
        bool lf = fr < 0.5;
        return ((lf && x > 1.5 && x < 3.5) || (!lf && x > 3.5 && x < 5.5)) ? 5.0 : 0.0;
    }
    if (y < 1.5)
    {
        if (side)
        {
            return (x > 2.5 && x < 4.5) ? 5.0 : 0.0;
        }
        return (x > 1.5 && x < 5.5) ? 5.0 : 0.0;
    }
    if (y < 2.5)
    {
        if (x > 1.5 && x < 5.5)
        {
            return 6.0;
        }
        if (side)
        {
            return 0.0;
        }
        if (x > 0.5 && x < 1.5)
        {
            return fr > 0.5 ? 2.0 : 0.0;
        }
        if (x > 5.5 && x < 6.5)
        {
            return fr < 0.5 ? 2.0 : 0.0;
        }
        return 0.0;
    }
    if (y < 3.5)
    {
        if (x > 1.5 && x < 5.5)
        {
            return 4.0;
        }
        if (side)
        {
            return 0.0;
        }
        return ((x > 0.5 && x < 1.5) || (x > 5.5 && x < 6.5)) ? 4.0 : 0.0;
    }
    if (y < 4.5)
    {
        if (x > 1.5 && x < 5.5)
        {
            return 4.0;
        }
        if (side)
        {
            return 0.0;
        }
        if (x > 0.5 && x < 1.5)
        {
            return fr < 0.5 ? 4.0 : 0.0;
        }
        if (x > 5.5 && x < 6.5)
        {
            return fr > 0.5 ? 4.0 : 0.0;
        }
        return 0.0;
    }
    if (y < 5.5)
    {
        if (x < 1.5 || x > 5.5)
        {
            return 0.0;
        }
        if (back)
        {
            return 1.0;
        }
        if (side)
        {
            return x < 2.5 ? 1.0 : 2.0;
        }
        return 2.0;
    }
    if (y < 6.5)
    {
        if (side)
        {
            if (x < 1.5 || x > 5.5)
            {
                return 0.0;
            }
            return x < 3.5 ? 1.0 : (x < 4.5 ? 3.0 : 2.0);
        }
        if (x < 0.5 || x > 6.5)
        {
            return 0.0;
        }
        if (back)
        {
            return 1.0;
        }
        if (x < 1.5 || x > 5.5)
        {
            return 1.0;
        }
        return (x < 2.5 || x > 4.5) ? 3.0 : 2.0;
    }
    return (x > 1.5 && x < 5.5) ? 1.0 : 0.0;
}

// Colours for the person codes.
vec3 charcol(float cd, vec3 tunic, vec3 hair)
{
    if (cd < 1.5)
    {
        return hair;
    }
    if (cd < 2.5)
    {
        return vec3(0.96, 0.78, 0.6);
    }
    if (cd < 3.5)
    {
        return vec3(0.08, 0.06, 0.1);
    }
    if (cd < 4.5)
    {
        return tunic;
    }
    if (cd < 5.5)
    {
        return vec3(0.3, 0.2, 0.12);
    }
    return vec3(0.35, 0.22, 0.1);
}

// Slime blob: ph 0 on the ground (wide and flat) to 1 at the top of the hop (narrow and tall).
// Codes: 0 none, 1 body, 2 eye, 3 highlight, 4 rim.
float slimepix(float x, float y, float ph)
{
    float a = 3.6 - 0.9 * ph;
    float b = 3.0 + 2.2 * ph;
    float dx = (x - 3.5) / a;
    float dy = y / b;
    float d = dx * dx + dy * dy;
    if (d > 1.0)
    {
        return 0.0;
    }
    float ey = floor(b * 0.5);
    if (abs(y - ey) < 0.5 && abs(abs(x - 3.5) - 1.5) < 0.5)
    {
        return 2.0;
    }
    if (abs(y - ey - 1.0) < 0.5 && abs(x - 2.0) < 0.5)
    {
        return 3.0;
    }
    if (d > 0.7)
    {
        return 4.0;
    }
    return 1.0;
}

// Chicken-like bird facing right (face = 1 mirrors it). peck = 1 puts the head down.
// Codes: 0 none, 1 body, 2 comb, 3 beak, 4 eye, 5 legs, 6 wing and tail shade.
float chickpix(float x0, float y, float face, float fr, float peck)
{
    float x = face > 0.5 ? 7.0 - x0 : x0;
    float hy = 5.5 - 3.0 * peck;
    if (abs(x - 5.5) < 1.0 && abs(y - hy) < 1.0)
    {
        return (x > 5.7 && y > hy + 0.2) ? 4.0 : 1.0;
    }
    if (abs(x - 5.0) < 0.6 && abs(y - hy - 1.5) < 0.6)
    {
        return 2.0;
    }
    if (abs(x - 7.0) < 0.5 && abs(y - hy + 0.5) < 0.6)
    {
        return 3.0;
    }
    float bdx = (x - 2.8) / 3.1;
    float bdy = (y - 3.2) / 2.3;
    if (bdx * bdx + bdy * bdy < 1.0)
    {
        if ((x < 1.5 && y > 3.5) || (abs(x - 3.0) < 1.1 && abs(y - 3.0) < 0.5))
        {
            return 6.0;
        }
        return 1.0;
    }
    if (y < 0.5 && (abs(x - (2.0 + fr)) < 0.5 || abs(x - (4.0 + fr)) < 0.5))
    {
        return 5.0;
    }
    return 0.0;
}

vec3 chickcol(float cd)
{
    if (cd < 1.5)
    {
        return vec3(0.95, 0.93, 0.88);
    }
    if (cd < 2.5)
    {
        return vec3(0.85, 0.15, 0.15);
    }
    if (cd < 3.5)
    {
        return vec3(1.0, 0.65, 0.1);
    }
    if (cd < 4.5)
    {
        return vec3(0.1, 0.08, 0.08);
    }
    if (cd < 5.5)
    {
        return vec3(0.95, 0.6, 0.1);
    }
    return vec3(0.72, 0.68, 0.6);
}

vec4 render(vec2 uv)
{
    // Game grid: integer-scaled pixels, 8x8 tiles.
    vec2 vres = floor(u_res / pixsz);
    float sc = max(floor(vres.y / 90.0), 1.0);
    vec2 gres = floor(vres / sc);
    vec2 g = floor(uv * gres);
    float gw = gres.x;
    vec2 mt = ceil(gres / 8.0);
    float night = daynight;

    // Screen clock: a new screen every scrdur seconds, the first 1.2 s of it a horizontal slide from the previous one.
    float tg = u_time * speed;
    float si = floor(tg / scrdur);
    float ts = tg - si * scrdur;
    float pr = clamp(ts / 1.2, 0.0, 1.0);
    pr = pr * pr * (3.0 - 2.0 * pr);
    float wx = g.x + floor(pr * gw);
    bool isnew = wx >= gw;
    float sidx = isnew ? si : si - 1.0;
    float tsc = isnew ? ts : ts + scrdur;
    vec2 p = vec2(isnew ? wx - gw : wx, g.y);

    // Per-screen layout: the cross of paths (row hr, column vc), the house and its torch.
    vec4 sp = noise((vec2(sidx, 7.0) + 0.5) / 256.0);
    vec4 sq = noise((vec2(sidx, 11.0) + 0.5) / 256.0);
    float hr = 5.0 + floor(sp.r * 0.999 * max(mt.y - 12.0, 1.0));
    float vc = 10.0 + floor(sp.g * 0.999 * max(mt.x - 20.0, 1.0));
    float hr8 = hr * 8.0;
    float vc8 = vc * 8.0;
    bool rightside = sp.b > 0.5;
    bool upper = sp.a > 0.5;
    float hx = rightside ? vc + 6.0 + floor(sq.r * 0.999 * max(mt.x - 10.0 - vc, 1.0)) : 2.0 + floor(sq.r * 0.999 * max(vc - 9.0, 1.0));
    float hy = upper ? hr + 2.0 + floor(sq.g * 0.999 * max(mt.y - hr - 5.0, 1.0)) : 1.0 + floor(sq.g * 0.999 * max(hr - 3.0, 1.0));
    float tqx = rightside ? hx - 1.0 : hx + 3.0;

    // Tile at this pixel.
    vec2 tl = floor(p / 8.0);
    vec2 l = p - tl * 8.0;
    float tx = tl.x;
    float ty = tl.y;
    vec4 n1 = noise((tl + 0.5 + sidx * vec2(41.0, 23.0)) / 256.0);
    vec4 n2 = noise((tl * 0.25 + sidx * vec2(13.0, 7.0) + vec2(100.0, 50.0)) / 256.0);
    bool onh = abs(ty - hr) < 0.5;
    bool onv = abs(tx - vc) < 0.5;
    bool wet = n2.r < 0.3;
    bool clr = abs(tx - vc) < 5.5 && abs(ty - hr) < 3.5;
    bool edg = tx < 0.5 || tx > mt.x - 1.5 || ty < 0.5 || ty > mt.y - 1.5;
    bool istree = edg || (!clr && ((n2.g > 0.68 && n1.r < 0.8) || n1.r > 0.95));
    float bidx = floor(n1.a * 63.99);
    vec2 bl = vec2(mod(bidx, 8.0), floor(bidx / 8.0));
    bool dotpix = (abs(l.x - bl.x) < 0.5 && abs(l.y - bl.y) < 0.5) || (abs(l.x - 7.0 + bl.x) < 0.5 && abs(l.y - 7.0 + bl.y) < 0.5);

    vec3 col = pal(0.30, 0.55, 0.50, hue);
    if (dotpix)
    {
        col = pal(0.30, 0.6, 0.38, hue);
    }

    if (onh || onv)
    {
        if (wet)
        {
            // Bridge: a path crossing water.
            col = pal(0.08, 0.55, 0.58, hue);
            float pq = onh ? l.x : l.y;
            if (mod(pq, 4.0) < 0.5)
            {
                col *= 0.7;
            }
            if ((onh && !onv && (l.y < 0.5 || l.y > 6.5)) || (onv && !onh && (l.x < 0.5 || l.x > 6.5)))
            {
                col = pal(0.07, 0.5, 0.32, hue);
            }
        }
        else
        {
            col = pal(0.11, 0.35, 0.82, hue);
            if ((onh && !onv && (l.y < 0.5 || l.y > 6.5)) || (onv && !onh && (l.x < 0.5 || l.x > 6.5)))
            {
                col *= 0.86;
            }
            if (dotpix)
            {
                col *= 0.75;
            }
        }
    }
    else if (tx > hx - 0.5 && tx < hx + 2.5 && ty > hy - 0.5 && ty < hy + 1.5)
    {
        // House: wall row with door and windows, roof row above it.
        float hxp = p.x - hx * 8.0;
        if (ty < hy + 0.5)
        {
            col = pal(0.10, 0.25, 0.92, hue);
            if (mod(l.y, 4.0) < 0.5)
            {
                col *= 0.88;
            }
            if (abs(tx - hx - 1.0) < 0.5)
            {
                if (l.x > 1.5 && l.x < 5.5 && l.y < 6.5)
                {
                    col = pal(0.07, 0.6, 0.35, hue);
                }
                if (l.x > 4.5 && l.x < 5.5 && l.y > 2.5 && l.y < 3.5)
                {
                    col = vec3(1.0, 0.85, 0.3);
                }
            }
            else if (l.x > 1.5 && l.x < 5.5 && l.y > 2.5 && l.y < 6.5)
            {
                col = (abs(l.x - 3.5) < 0.6 || abs(l.y - 4.5) < 0.6) ? pal(0.07, 0.6, 0.35, hue) : vec3(1.0, 0.85, 0.45) * (1.0 + 0.5 * night);
            }
        }
        else if (abs(hxp - 11.5) <= 12.0 - l.y * 0.9)
        {
            col = pal(0.01, 0.75, 0.72, hue);
            if (mod(l.y, 2.0) < 1.0)
            {
                col *= 0.82;
            }
        }
    }
    else if (abs(tx - tqx) < 0.5 && abs(ty - hy) < 0.5)
    {
        // Torch with a flickering flame.
        float fl = mod(floor(tg * 9.0), 3.0);
        if (l.x > 2.5 && l.x < 4.5 && l.y < 4.5)
        {
            col = pal(0.08, 0.6, 0.35, hue);
        }
        else if (l.y > 4.5 && l.y < 6.5 + step(1.5, fl) && abs(l.x - 3.5 + 0.5 * step(fl, 0.5)) < 2.1 - (l.y - 4.5) * 0.45)
        {
            col = mix(vec3(1.0, 0.45, 0.1), vec3(1.0, 0.9, 0.3), step(l.y, 5.5));
        }
    }
    else if (istree)
    {
        float dx = l.x - 3.5;
        float dy = l.y - 4.5;
        float d2 = dx * dx + dy * dy;
        if (d2 < 9.5)
        {
            col = pal(0.33, 0.7, 0.34 + 0.03 * l.y, hue);
            if (d2 > 6.8)
            {
                col *= 0.7;
            }
            else if (dx < -0.5 && dy > 0.5)
            {
                col *= 1.25;
            }
        }
        else if (l.x > 2.5 && l.x < 4.5 && l.y < 2.5)
        {
            col = pal(0.08, 0.6, 0.35, hue);
        }
    }
    else if (wet)
    {
        // Water with a shimmer of diagonal sparkles that drift with time.
        float wsp = mod(l.x + 3.0 * l.y + floor(tg * 3.0) + tx * 5.0 + ty * 3.0, 9.0);
        col = pal(0.56, 0.65, 0.68, hue);
        if (wsp < 1.0)
        {
            col = pal(0.54, 0.35, 0.95, hue);
        }
    }
    else if (!clr && n1.g > 0.95)
    {
        float dx = l.x - 3.5;
        float dy = l.y - 2.5;
        if (dx * dx * 0.6 + dy * dy * 1.4 < 5.5)
        {
            col = pal(0.10, 0.08, 0.58, hue);
            if (dx < 0.0 && dy > 0.0)
            {
                col = pal(0.10, 0.06, 0.78, hue);
            }
            else if (dy < -0.5)
            {
                col *= 0.8;
            }
        }
    }
    else if (n1.b > 0.9 && dotpix)
    {
        col = hsv2rgb(vec3(fract(n1.r * 7.0), 0.6, 1.0));
    }

    // Beat hop shared by the villagers and the bird.
    float bp = fract(u_beat);
    float bump = 4.0 * bp * (1.0 - bp);
    float hopb = floor(pulse * 3.0 * bump + 0.5);

    // NPC 2: slime hopping on every beat, drifting a little.
    if (npcn > 1.5)
    {
        float sx0 = vc8 + 20.0 + floor(tri(tg * 0.07 + sq.a * 3.0) * 14.0);
        float sy0 = hr8 + 16.0 + floor((0.35 + 0.65 * pulse) * 5.0 * bump + 0.5);
        vec2 r = p - vec2(sx0, sy0);
        if (r.x > -0.5 && r.x < 7.5 && r.y > -0.5 && r.y < 7.5)
        {
            float sl = slimepix(r.x, r.y, bump);
            if (sl > 0.5)
            {
                col = sl < 1.5 ? vec3(0.3, 0.85, 0.5) : (sl < 2.5 ? vec3(0.05, 0.1, 0.1) : (sl < 3.5 ? vec3(0.9, 1.0, 0.95) : vec3(0.15, 0.55, 0.35)));
            }
        }
    }

    // NPC 3: bird walking a small rectangle in steps and pecking at the corners of its rhythm.
    if (npcn > 2.5)
    {
        float cst = floor(tg * 3.0 + sq.b * 20.0);
        float cprog = floor(cst / 6.0) * 4.0 + min(mod(cst, 6.0), 4.0);
        float cs = mod(cprog * 2.0, 48.0);
        vec2 cpos;
        if (cs < 16.0)
        {
            cpos = vec2(cs, 0.0);
        }
        else if (cs < 24.0)
        {
            cpos = vec2(16.0, cs - 16.0);
        }
        else if (cs < 40.0)
        {
            cpos = vec2(40.0 - cs, 8.0);
        }
        else
        {
            cpos = vec2(0.0, 48.0 - cs);
        }
        float peck = mod(cst, 6.0) > 3.5 ? 1.0 : 0.0;
        float face = cs < 24.0 ? 0.0 : 1.0;
        vec2 r = p - (cpos + vec2(vc8 - 36.0, hr8 - 24.0 + (1.0 - peck) * min(hopb, 2.0)));
        if (r.x > -0.5 && r.x < 7.5 && r.y > -0.5 && r.y < 7.5)
        {
            float cd = chickpix(r.x, r.y, face, mod(cst, 2.0), peck);
            if (cd > 0.5)
            {
                col = chickcol(cd);
            }
        }
    }

    // NPC 1: villager walking up and down the vertical path.
    if (npcn > 0.5)
    {
        float va = tg * 0.05 + sq.b;
        float vy = 8.0 + floor(tri(va) * (mt.y - 4.0) * 8.0);
        vec2 r = p - vec2(vc8, vy + hopb);
        if (r.x > -0.5 && r.x < 7.5 && r.y > -0.5 && r.y < 7.5)
        {
            float cd = heropix(r.x, r.y, fract(va) < 0.5 ? 1.0 : 0.0, mod(floor(vy / 3.0), 2.0));
            if (cd > 0.5)
            {
                col = charcol(cd, vec3(0.8, 0.3, 0.25), vec3(0.8, 0.8, 0.8));
            }
        }
    }

    // NPC 4: second villager pacing along the horizontal path.
    if (npcn > 3.5)
    {
        float vb = tg * 0.043 + sq.a;
        float vx = 8.0 + floor(tri(vb) * (gw - 24.0));
        vec2 r = p - vec2(vx, hr8 + hopb);
        if (r.x > -0.5 && r.x < 7.5 && r.y > -0.5 && r.y < 7.5)
        {
            float cd = heropix(r.x, r.y, fract(vb) < 0.5 ? 2.0 : 3.0, mod(floor(vx / 3.0), 2.0));
            if (cd > 0.5)
            {
                col = charcol(cd, vec3(0.9, 0.75, 0.2), vec3(0.25, 0.15, 0.1));
            }
        }
    }

    // Hero: enters from the left, walks to the crossing, up to the top and back, down to the bottom and back, then leaves to the right.
    {
        float ytop = (mt.y - 2.0) * 8.0;
        float c1 = vc8 + 8.0;
        float c2 = c1 + ytop - hr8;
        float c3 = c2 + ytop - hr8;
        float c4 = c3 + hr8;
        float c5 = c4 + hr8;
        float c6 = c5 + gw - vc8;
        float s = clamp(tsc / (scrdur - 0.4), 0.0, 1.0) * c6;
        vec2 hp;
        float hd;
        if (s < c1)
        {
            hp = vec2(s - 8.0, hr8);
            hd = 2.0;
        }
        else if (s < c2)
        {
            hp = vec2(vc8, hr8 + s - c1);
            hd = 1.0;
        }
        else if (s < c3)
        {
            hp = vec2(vc8, ytop - (s - c2));
            hd = 0.0;
        }
        else if (s < c4)
        {
            hp = vec2(vc8, hr8 - (s - c3));
            hd = 0.0;
        }
        else if (s < c5)
        {
            hp = vec2(vc8, s - c4);
            hd = 1.0;
        }
        else
        {
            hp = vec2(vc8 + s - c5, hr8);
            hd = 2.0;
        }
        vec2 r = p - floor(hp);
        if (r.x > -0.5 && r.x < 7.5 && r.y > -0.5 && r.y < 7.5)
        {
            float cd = heropix(r.x, r.y, hd, mod(floor(s / 3.0), 2.0));
            if (cd > 0.5)
            {
                col = charcol(cd, vec3(0.2, 0.45, 0.9), vec3(0.5, 0.28, 0.1));
            }
        }
    }

    // Day / night: cool dim tint, warm light around the torch.
    vec2 td = p - vec2(tqx * 8.0 + 4.0, hy * 8.0 + 6.0);
    float glow = clamp(1.0 - dot(td, td) / 576.0, 0.0, 1.0);
    float flick = 0.8 + 0.2 * step(1.5, mod(floor(tg * 9.0), 3.0));
    col = mix(col, col * vec3(0.30, 0.38, 0.68), night);
    col += vec3(1.0, 0.55, 0.18) * glow * glow * 0.75 * flick * night;
    return vec4(col, 1.0);
}
