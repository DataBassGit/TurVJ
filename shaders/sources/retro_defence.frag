// @name Retro: city defense
// @type source
// @scale 0.1667
// @filter nearest
// @param speed 0 3 1 Speed
// @param dens 0 1 0.7 Attack density
// @param palet 0 1 0 Palette
// @param pulse 0 1 0.5 Hit
// @param stars 0 1 0.6 Stars
// @param tlen 0.1 1 0.5 Trail length
// Night-sky city defence playing itself: six pixel cities and three launcher mounds, enemy streaks dive in with thin trails, rising shots meet them in flickering round blasts; a city that is hit stays rubble until the next wave.
// Stateless: 3.2 s rounds, five rounds per wave, six attack slots per round; each slot reads one noise texel (start, target, delay, blast point), the leaking round of each slot comes from a cheap per-wave hash.
// Per pixel: 7 noise reads (6 slots + stars), 2 trig (final hue rotation), one 6-iteration loop; one sixth size (160x90 game pixels).
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Cheap arithmetic hash 0..1 (no sin), used only for small per-wave decisions.
float hsh(float x)
{
    x = fract(x * 0.1031);
    x *= x + 33.33;
    return fract(x * (x + x));
}

// a mod b for whole numbers stored in floats (robust against division rounding, works for negative a).
float imod(float a, float b)
{
    return a - b * floor((a + 0.5) / b);
}

// Rotate the hue of c by a turns (rotation around the grey axis).
vec3 huerot(vec3 c, float a)
{
    float an = a * 6.2831853;
    float cs = cos(an);
    float sn = sin(an);
    vec3 k = vec3(0.57735027);
    return c * cs + cross(k, c) * sn + k * dot(k, c) * (1.0 - cs);
}

// Centre column of city c (0..5): three on each side of the middle launcher.
float cityx(float c, float vw)
{
    float side = step(2.5, c);
    return floor(vw * (0.2 + 0.09 * (c - 3.0 * side) + 0.42 * side));
}

// Centre column of launcher b (0..2).
float basex(float b, float vw)
{
    return floor(vw * (0.07 + 0.43 * b));
}

// Round (0..4) of wave w in which slot s lets its streak through to its city; 5 or more means never (about one slot in three leaks per wave).
float leakr(float w, float s)
{
    return floor(hsh(w * 7.31 + s * 1.37 + 0.5) * 14.0);
}

// Position along a one-pixel digital line (0 at f0, 1 at f1) when pixel centre p lies on the line from a along unit direction d
// (length ln) between fractions f0 and f1 of its length; -1 otherwise.
float segpix(vec2 p, vec2 a, vec2 d, float ln, float f0, float f1)
{
    vec2 q = p - a;
    float al = dot(q, d) / ln;
    float pd = abs(dot(q, vec2(-d.y, d.x)));
    if (pd <= 0.5 * max(abs(d.x), abs(d.y)) && al >= f0 && al <= f1)
    {
        return (al - f0) / max(f1 - f0, 0.001);
    }
    return -1.0;
}

vec4 render(vec2 uv)
{
    vec2 vp = floor(uv * u_res);
    vec2 pc = vp + 0.5;
    float vw = u_res.x;
    float vh = u_res.y;
    float gy = 4.0;
    float bt = 1.0 - fract(u_beat);
    float gt = u_time * speed;

    // Clock: rounds of rt seconds, five rounds per wave. A streak flies tf seconds, a blast lasts ed seconds.
    float rt = 3.2;
    float tf = 2.0;
    float ed = 0.7;
    float k = floor(gt / rt);
    float t0 = gt - k * rt;
    float w = floor((k + 0.5) / 5.0);
    float r = k - w * 5.0;
    float na = floor(1.5 + dens * 5.0);
    float wfl = r < 0.5 ? max(1.0 - t0 / 0.6, 0.0) : 0.0;

    // Sky: stepped, dithered gradient and twinkling stars.
    float hy = clamp((vp.y - gy) / max(vh - gy, 1.0), 0.0, 1.0);
    float band = floor(hy * 8.0 + 0.5 * mod(vp.x + vp.y, 2.0)) / 8.0;
    vec3 col = mix(vec3(0.16, 0.05, 0.22), vec3(0.01, 0.01, 0.06), clamp(band * 1.6, 0.0, 1.0));
    col += vec3(0.08, 0.06, 0.12) * wfl;
    vec4 sn = noise(pc / 256.0);
    float star = step(1.0 - 0.03 * stars, sn.r) * step(0.2, hy) * step(0.01, stars);
    float tw = 0.45 + 0.55 * step(0.35, fract(sn.g * 9.0 + u_time * 0.7));
    col = mix(col, vec3(0.85, 0.85, 1.0) * tw, star);

    // Ground strip.
    float ly = vp.y - gy;
    vec3 earth = vec3(0.55, 0.42, 0.18);
    if (vp.y < gy)
    {
        float dth = mod(vp.x + vp.y * 2.0, 4.0);
        col = earth * (vp.y > gy - 1.5 ? 1.15 : (dth < 0.5 ? 0.8 : 1.0));
    }

    // Three launcher mounds with ammo pips and a barrel.
    float bi = vp.x < vw * 0.285 ? 0.0 : (vp.x < vw * 0.715 ? 1.0 : 2.0);
    float bdx = abs(vp.x - basex(bi, vw));
    if (ly >= 0.0 && ly < 5.0 && bdx < 7.5 - ly * 1.2)
    {
        col = earth * (1.0 - 0.06 * ly);
        if (abs(ly - 2.0) < 0.5 && imod(bdx, 2.0) < 0.5 && bdx < 4.5)
        {
            col = vec3(0.3, 0.55, 0.95);
        }
    }
    if (ly >= 5.0 && ly < 7.0 && bdx < 0.5)
    {
        col = vec3(0.85, 0.85, 0.9);
    }

    // Six cities. City c belongs to slot (c - w) mod 6 in wave w; it is rubble after that slot's leaking streak lands.
    float side = step(vw * 0.5, vp.x);
    float cl = clamp(floor((vp.x / vw - 0.2 - 0.42 * side) / 0.09 + 0.5), 0.0, 2.0);
    float ci = cl + 3.0 * side;
    float lx = vp.x - cityx(ci, vw);
    if (abs(lx) < 5.5 && ly >= 0.0 && ly < 9.0)
    {
        float cs = imod(ci - w, 6.0);
        float clr = leakr(w, cs);
        bool dead = cs < na - 0.5 && clr < 4.5 && (r > clr + 0.5 || (abs(r - clr) < 0.5 && t0 > tf + 0.15));
        if (dead)
        {
            float rh = 1.0 + imod(lx + ci, 2.0);
            if (ly < rh)
            {
                col = vec3(0.3, 0.26, 0.3);
                if (ly > rh - 1.5 && imod(lx + floor(u_time * 5.0), 3.0) < 0.5)
                {
                    col = vec3(1.0, 0.45, 0.1);
                }
            }
        }
        else
        {
            float bc = floor((lx + 5.0) * 0.5);
            float hb = min(2.0 + imod(bc * 5.0 + ci * 3.0, 7.0), 9.0 - abs(lx));
            if (ly < hb)
            {
                vec3 cc = hsv2rgb(vec3(0.5 + 0.03 * ci, 0.55, 0.75));
                bool win = imod(lx, 2.0) > 0.5 && imod(ly, 2.0) > 0.5 && ly < hb - 1.0;
                col = win ? vec3(1.0, 0.9, 0.45) : cc;
                if (wfl > 0.0 && fract(t0 * 8.0) < 0.5)
                {
                    col = mix(col, vec3(1.0), 0.6 * wfl);
                }
            }
        }
    }

    // Attack slots. Slot i of round k: one noise texel gives start column, target column, launch delay and blast point.
    for (int i = 0; i < 6; i++)
    {
        float fi = float(i);
        vec4 n = noise((vec2(k, fi * 9.0 + 3.0) + 0.5) / 256.0);
        float act = step(fi, na - 0.5);
        float lk = abs(r - leakr(w, fi)) < 0.5 ? 1.0 : 0.0;
        float tau = t0 - (1.0 - lk) * 0.5 * n.b;
        vec2 sp = vec2(floor(vw * (0.04 + 0.92 * n.r)) + 0.5, vh + 0.5);
        vec2 tp = vec2(floor(vw * (0.06 + 0.88 * n.g)) + 0.5, gy + 0.5);
        if (lk > 0.5)
        {
            tp = vec2(cityx(imod(fi + w, 6.0), vw) + 0.5, gy + 3.5);
        }
        float fe = lk > 0.5 ? 1.0 : 0.45 + 0.35 * n.a;
        float te = fe * tf;
        vec2 dv = tp - sp;
        float ln = length(dv);
        vec2 dn = dv / ln;
        float f = tau / tf;

        if (act > 0.5)
        {
            // Streak with its fading trail; it is wiped the moment its blast starts.
            if (tau >= 0.0 && tau < te)
            {
                float sa = segpix(pc, sp, dn, ln, max(f - tlen, 0.0), f);
                if (sa >= 0.0)
                {
                    col = mix(vec3(0.35, 0.05, 0.1), vec3(1.0, 0.35, 0.25), sa);
                }
                vec2 hp = floor(sp + dv * f);
                if (abs(vp.x - hp.x) < 0.5 && abs(vp.y - hp.y) < 0.5)
                {
                    col = fract(u_time * 6.0) < 0.5 ? vec3(1.0) : vec3(1.0, 0.9, 0.4);
                }
            }

            // Defensive shot from the nearest launcher, timed to arrive exactly at the blast point, and its target cross.
            vec2 mp = floor(sp + dv * fe) + 0.5;
            float bs = mp.x < vw * 0.285 ? 0.0 : (mp.x < vw * 0.715 ? 1.0 : 2.0);
            vec2 bp = vec2(basex(bs, vw) + 0.5, gy + 6.5);
            vec2 sv = mp - bp;
            float sl = max(length(sv), 1.0);
            float tr = sl / (vh * 1.6);
            float tl = te - tr;
            if (lk < 0.5 && tau >= tl && tau < te)
            {
                float g = (tau - tl) / tr;
                vec2 sdn = sv / sl;
                if (segpix(pc, bp, sdn, sl, 0.0, g) >= 0.0)
                {
                    col = vec3(0.25, 0.45, 1.0);
                }
                vec2 shp = floor(bp + sv * g);
                if (abs(vp.x - shp.x) < 0.5 && abs(vp.y - shp.y) < 0.5)
                {
                    col = vec3(1.0);
                }
                vec2 xd = abs(vp - floor(mp));
                if (abs(xd.x - xd.y) < 0.5 && xd.x > 0.5 && xd.x < 1.5 && fract(u_time * 5.0) < 0.6)
                {
                    col = vec3(0.6, 0.9, 1.0);
                }
            }

            // Round blast: grows then shrinks, flickering colours; a leaking streak gives a bigger blast on its city.
            vec2 ec = lk > 0.5 ? tp : mp;
            float er = lk > 0.5 ? 9.0 : 6.0;
            float ue = (tau - te) / ed;
            if (ue >= 0.0 && ue < 1.0)
            {
                float rad = er * (1.0 - abs(2.0 * ue - 1.0)) * (1.0 + 0.3 * pulse * bt) + 0.5;
                vec2 dq = pc - ec;
                float d2 = dot(dq, dq);
                if (d2 < rad * rad)
                {
                    float cix = imod(floor(u_time * 15.0) + fi + floor(d2 * 0.08), 4.0);
                    vec3 xc = cix < 0.5 ? vec3(1.0) : (cix < 1.5 ? vec3(1.0, 0.9, 0.2) : (cix < 2.5 ? vec3(1.0, 0.3, 0.6) : vec3(0.3, 0.9, 1.0)));
                    col = xc * (1.0 + pulse * 0.6 * bt);
                }
            }
        }
    }

    col = huerot(clamp(col, 0.0, 1.0), palet);
    col = floor(clamp(col, 0.0, 1.0) * 15.0 + 0.5) / 15.0;
    return vec4(col, 1.0);
}
