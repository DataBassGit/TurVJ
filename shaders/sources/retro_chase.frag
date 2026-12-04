// @name Retro: maze chase
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 3 1 Speed
// @param gridn 3 6 4 Grid size
// @param palet 0 1 0 Wall color
// @param nchase 1 4 3 Chaser count
// @param wthick 1 3 1 Wall thickness
// @param pulse 0 1 0.5 Hit
// Top-down dot-eating chase: a lattice of corridors between 2x2 wall blocks, a square robot critter eats dots along a rectangular circuit while one-eyed spiky bugs trail it or run head-on.
// Up to four noise reads per pixel, no trig; characters follow closed-form rectangle paths, every round the circuit changes and all dots come back with a flash; quarter size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Circuit rectangle on the lattice of nodes from noise r: (i0, j0, width, height) in nodes.
// Width + height is always sS, so every circuit has the same perimeter 6 * sS tiles.
vec4 rectof(vec4 r, float sS, float na, float nb)
{
    float wmin = max(1.0, sS - nb);
    float wmax = min(na, sS - 1.0);
    float w = wmin + floor(r.x * 0.999 * (wmax - wmin + 1.0));
    float h = sS - w;
    float i0 = floor(r.y * 0.999 * (na - w + 1.0));
    float j0 = floor(r.z * 0.999 * (nb - h + 1.0));
    return vec4(i0, j0, w, h);
}

// Position (tile units, tile centre = +0.5) and heading at arclength s along rectangle rc.
// Starts at the lower-left corner, goes right first; rev = 1 runs the same circuit the other way.
vec4 rectpath(vec4 rc, float s, float rev)
{
    float w3 = rc.z * 3.0;
    float h3 = rc.w * 3.0;
    float perim = 2.0 * (w3 + h3);
    float u = mod(s, perim);
    if (rev > 0.5)
    {
        u = mod(perim - u, perim);
    }
    vec2 o = vec2(1.5 + 3.0 * rc.x, 1.5 + 3.0 * rc.y);
    vec2 pp = o;
    vec2 dr = vec2(1.0, 0.0);
    if (u < w3)
    {
        pp = o + vec2(u, 0.0);
    }
    else if (u < w3 + h3)
    {
        pp = o + vec2(w3, u - w3);
        dr = vec2(0.0, 1.0);
    }
    else if (u < 2.0 * w3 + h3)
    {
        pp = o + vec2(w3 - (u - w3 - h3), h3);
        dr = vec2(-1.0, 0.0);
    }
    else
    {
        pp = o + vec2(0.0, h3 - (u - 2.0 * w3 - h3));
        dr = vec2(0.0, -1.0);
    }
    if (rev > 0.5)
    {
        dr = -dr;
    }
    return vec4(pp, dr);
}

// Robot critter, 8x8, y = 0 is the top row. 0 none, 1 body, 2 eye white, 3 pupil, 4 accent. fr = animation frame, fc = heading.
float herospr(float x, float y, float fr, vec2 fc)
{
    if (y < 0.5)
    {
        float ax = fr < 0.5 ? 3.0 : 4.0;
        return abs(x - ax) < 0.5 ? 4.0 : 0.0;
    }
    if (y < 5.5)
    {
        if (x < 0.5 || x > 6.5)
        {
            return 0.0;
        }
        if (y < 1.5 && (x < 1.5 || x > 5.5))
        {
            return 0.0;
        }
        if (y > 1.5 && y < 3.5)
        {
            bool eyel = x < 2.5;
            bool eyer = x > 4.5;
            if (eyel || eyer)
            {
                float px = eyel ? (fc.x < -0.5 ? 1.0 : 2.0) : (fc.x > 0.5 ? 6.0 : 5.0);
                float py = fc.y > 0.5 ? 2.0 : 3.0;
                return (abs(x - px) < 0.5 && abs(y - py) < 0.5) ? 3.0 : 2.0;
            }
        }
        if (y > 4.5)
        {
            return mod(x + fr, 2.0) < 0.5 ? 4.0 : 1.0;
        }
        return 1.0;
    }
    if (y < 6.5)
    {
        return (abs(x - 2.0) < 0.5 || abs(x - 5.0) < 0.5) ? 1.0 : 0.0;
    }
    if (fr < 0.5)
    {
        return ((x > 0.5 && x < 2.5) || (x > 4.5 && x < 6.5)) ? 1.0 : 0.0;
    }
    return ((x > 1.5 && x < 3.5) || (x > 3.5 && x < 5.5)) ? 1.0 : 0.0;
}

// One-eyed spiky bug, 8x8, same codes as the critter. kind 2 and 3 grow an extra top spike.
float bugspr(float x, float y, float fr, vec2 fc, float kind)
{
    if (y < 0.5)
    {
        float s1 = fr < 0.5 ? 1.0 : 2.0;
        bool spk = abs(x - s1) < 0.5 || abs(x - (7.0 - s1)) < 0.5;
        if (kind > 1.5 && abs(x - (fr < 0.5 ? 3.0 : 4.0)) < 0.5)
        {
            spk = true;
        }
        return spk ? 1.0 : 0.0;
    }
    if (y > 6.5)
    {
        bool lg = false;
        if (fr < 0.5)
        {
            lg = abs(x - 1.0) < 0.5 || abs(x - 3.0) < 0.5 || abs(x - 4.0) < 0.5 || abs(x - 6.0) < 0.5;
        }
        else
        {
            lg = abs(x) < 0.5 || abs(x - 2.0) < 0.5 || abs(x - 5.0) < 0.5 || abs(x - 7.0) < 0.5;
        }
        return lg ? 1.0 : 0.0;
    }
    float hw = y < 1.5 ? 1.5 : (y < 2.5 ? 2.5 : (y < 5.5 ? 3.5 : 2.5));
    if (abs(x - 3.5) > hw)
    {
        return 0.0;
    }
    if (y > 2.5 && y < 4.5 && x > 1.5 && x < 5.5)
    {
        float px = 3.0 + fc.x;
        float py = fc.y > 0.5 ? 3.0 : 4.0;
        bool pup = abs(y - py) < 0.5 && abs(x - px - 0.5) < 0.75;
        return pup ? 3.0 : 2.0;
    }
    return 1.0;
}

vec4 render(vec2 uv)
{
    // Maze geometry: border ring, corridor lines every 3 tiles, 2x2 wall blocks between them.
    float gn = floor(gridn + 0.5);
    float rows = 3.0 * gn;
    float ts = max(floor(u_res.y / rows), 3.0);
    float nfit = floor(u_res.x / ts);
    float na = max(floor((nfit - 3.0) / 3.0), 2.0);
    float cols = 3.0 * na + 3.0;
    float nb = gn - 1.0;
    vec2 org = floor((u_res - vec2(cols, rows) * ts) * 0.5);
    vec2 pos = floor(uv * u_res) - org;
    vec3 floorc = vec3(0.012, 0.012, 0.04);
    if (pos.x < 0.0 || pos.y < 0.0 || pos.x >= cols * ts || pos.y >= rows * ts)
    {
        return vec4(floorc, 1.0);
    }
    vec2 tl = floor(pos / ts);
    vec2 l = pos - tl * ts;
    vec2 tq = tl - 1.0;
    float mx = mod(tq.x, 3.0);
    float my = mod(tq.y, 3.0);
    float ringx = step(tl.x, 0.5) + step(cols - 1.5, tl.x);
    float ringy = step(tl.y, 0.5) + step(rows - 1.5, tl.y);
    bool ring = (ringx + ringy) > 0.5;
    bool blockt = !ring && mx > 0.5 && my > 0.5;

    // Rounds: one lap of the hero's circuit (4 tiles per second), then a new circuit and all dots return.
    float sS = min(na, nb) + 2.0;
    float perim = 6.0 * sS;
    float tr = perim / 4.0;
    float tt = u_time * speed;
    float rd = floor(tt / tr);
    float lt = tt - rd * tr;
    float sh = 4.0 * lt;
    vec4 rh = noise((vec2(rd, 3.0) + 0.5) / 256.0);
    vec4 rcH = rectof(rh, sS, na, nb);
    float revH = step(0.5, rh.w);

    float flash = max(1.0 - lt / 0.7, 0.0);
    float bt = 1.0 - fract(u_beat);
    float lum = 1.0 + pulse * 0.9 * bt * bt;
    vec3 wcol = hsv2rgb(vec3(0.6 + palet, 0.8, 0.95));
    vec3 col = floorc;

    if (ring || blockt)
    {
        float wth = floor(wthick + 0.5);
        float de = 99.0;
        if (ring)
        {
            if (tl.x < 0.5)
            {
                de = min(de, ts - 1.0 - l.x);
            }
            if (tl.x > cols - 1.5)
            {
                de = min(de, l.x);
            }
            if (tl.y < 0.5)
            {
                de = min(de, ts - 1.0 - l.y);
            }
            if (tl.y > rows - 1.5)
            {
                de = min(de, l.y);
            }
        }
        else
        {
            float lx = (mx - 1.0) * ts + l.x;
            float ly = (my - 1.0) * ts + l.y;
            float dxe = min(lx, 2.0 * ts - 1.0 - lx);
            float dye = min(ly, 2.0 * ts - 1.0 - ly);
            de = min(dxe, dye);
            if (dxe + dye < 1.5)
            {
                de = -1.0;
            }
        }
        if (de > -0.5)
        {
            vec3 wl = mix(wcol, vec3(1.0), flash * 0.7) * lum;
            if (de < wth)
            {
                col = wl;
            }
            else if (de < wth + 2.0)
            {
                col = wl * 0.3;
            }
            else if (blockt)
            {
                col = wcol * 0.1;
                vec4 rb = noise((vec2(floor(tq.x / 3.0), floor(tq.y / 3.0)) + vec2(5.5, 40.5)) / 256.0);
                if (rb.x < 0.3 && de > wth + 2.5 && de < wth + 3.5)
                {
                    col = wl * 0.5;
                }
                else if (rb.x > 0.75 && de > wth + 3.5)
                {
                    col = wcol * (0.2 + 0.4 * pulse * bt);
                }
            }
        }
    }
    else
    {
        // Corridor tile: dot, power pellet on lattice nodes, and the blinking bonus gem.
        float dotr = ts * 0.13 + 0.4;
        vec2 dd = abs(l - (ts - 1.0) * 0.5);
        float dsum = dd.x + dd.y;
        float isnode = step(mx, 0.5) * step(my, 0.5);
        float w3 = 3.0 * rcH.z;
        float h3 = 3.0 * rcH.w;
        float bx = 3.0 * (rcH.x + rcH.z);
        float by = 3.0 * (rcH.y + rcH.w);
        bool isbonus = abs(tq.x - bx) < 0.5 && abs(tq.y - by) < 0.5 && sh < w3 + h3;
        if (isbonus)
        {
            if (fract(u_time * 2.0) > 0.4)
            {
                vec2 sq = floor(l * (8.0 / ts));
                float gd = abs(sq.x - 3.5) + abs(sq.y - 3.5);
                if (gd < 4.0)
                {
                    col = gd < 1.6 ? vec3(1.0, 0.95, 0.6) : hsv2rgb(vec3(0.9 + palet, 0.8, 1.0));
                }
            }
        }
        else if (dsum < dotr * 2.3)
        {
            float gx = tq.x - 3.0 * rcH.x;
            float gy = tq.y - 3.0 * rcH.y;
            float pr = 2.0 * (w3 + h3);
            float uu = -1.0;
            if (abs(gy) < 0.5 && gx > -0.5 && gx < w3 + 0.5)
            {
                uu = gx;
            }
            else if (abs(gx - w3) < 0.5 && gy > -0.5 && gy < h3 + 0.5)
            {
                uu = w3 + gy;
            }
            else if (abs(gy - h3) < 0.5 && gx > -0.5 && gx < w3 + 0.5)
            {
                uu = 2.0 * w3 + h3 - gx;
            }
            else if (abs(gx) < 0.5 && gy > -0.5 && gy < h3 + 0.5)
            {
                uu = pr - gy;
            }
            if (revH > 0.5 && uu > -0.5)
            {
                uu = mod(pr - uu, pr);
            }
            bool eaten = uu > -0.5 && sh >= uu;
            if (!eaten)
            {
                if (isnode > 0.5)
                {
                    if (dsum < dotr * 2.2 && fract(u_time * 2.5) > 0.35)
                    {
                        col = vec3(1.0, 0.5, 0.7);
                    }
                }
                else if (dsum < dotr)
                {
                    col = vec3(1.0, 0.82, 0.5);
                }
            }
        }
    }

    // Characters: tile-sized 8x8 sprites snapped to whole pixels. Bugs first, hero on top.
    float fr = mod(floor(tt * 6.0), 2.0);
    float scode = 0.0;
    vec3 sbase = vec3(0.0);
    for (int k = 0; k < 4; k++)
    {
        float fk = float(k);
        if (fk > nchase - 0.5)
        {
            break;
        }
        vec4 pp = vec4(0.0);
        float vis = 1.0;
        if (k == 0 || k == 2)
        {
            float sk = sh - (k == 0 ? 4.5 : 11.0);
            vis = step(0.0, sk);
            pp = rectpath(rcH, sk, revH);
        }
        else
        {
            vec4 rk = noise((vec2(rd, 20.0 + fk) + 0.5) / 256.0);
            pp = rectpath(rectof(rk, sS, na, nb), sh + rk.w * perim, step(0.5, fract(rk.w * 13.7)));
        }
        vec2 cpx = floor(pp.xy * ts + 0.5);
        vec2 rel = pos - (cpx - floor(ts * 0.5));
        if (vis > 0.5 && rel.x > -0.5 && rel.y > -0.5 && rel.x < ts - 0.5 && rel.y < ts - 0.5)
        {
            vec2 sq = floor(rel * (8.0 / ts));
            float code = bugspr(sq.x, 7.0 - sq.y, fr, pp.zw, fk);
            if (code > 0.5)
            {
                scode = code;
                float bh = fk < 0.5 ? 0.33 : (fk < 1.5 ? 0.78 : (fk < 2.5 ? 0.47 : 0.92));
                sbase = hsv2rgb(vec3(bh, 0.85, 1.0));
            }
        }
    }
    vec4 hp = rectpath(rcH, sh, revH);
    vec2 hcpx = floor(hp.xy * ts + 0.5);
    vec2 hrel = pos - (hcpx - floor(ts * 0.5));
    float hvis = (lt > 0.6 || fract(lt * 9.0) > 0.5) ? 1.0 : 0.0;
    if (hvis > 0.5 && hrel.x > -0.5 && hrel.y > -0.5 && hrel.x < ts - 0.5 && hrel.y < ts - 0.5)
    {
        vec2 hq = floor(hrel * (8.0 / ts));
        float hcode = herospr(hq.x, 7.0 - hq.y, fr, hp.zw);
        if (hcode > 0.5)
        {
            scode = hcode;
            sbase = hsv2rgb(vec3(0.2, 0.85, 1.0));
        }
    }
    if (scode > 0.5)
    {
        col = scode < 1.5 ? sbase : (scode < 2.5 ? vec3(0.96, 0.96, 1.0) : (scode < 3.5 ? vec3(0.04, 0.04, 0.12) : mix(sbase, vec3(1.0), 0.55)));
    }
    return vec4(col, 1.0);
}
