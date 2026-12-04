// @name Retro: space rocks
// @type source
// @scale 0.25
// @param speed 0 3 1 Speed
// @param rocks 2 6 6 Rock count
// @param thick 0.5 3 1 Line thickness
// @param glow 0 2 1 Glow
// @param hue 0 1 0.33 Color (0 = white)
// @param frate 0.3 3 1 Fire rate
// @param pulse 0 1 0.5 Hit
// @param stars 0 1 0.5 Stars
// Vector-monitor space shooter: a small ship turns, thrusts and fires; up to six wire-frame rocks drift across a wrap-around screen and burst into line fragments.
// No noise reads and no trig: arithmetic hashes, rocks culled by bounding circle (one atan only for a rock near the pixel), 6 shot segments, 2 ship segments.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Cheap arithmetic hash (no sin): four pseudo-random values 0..1 from one float.
vec4 hash4(float n)
{
    vec4 q = fract(vec4(n) * vec4(0.1031, 0.1030, 0.0973, 0.1099));
    q += dot(q, q.wzxy + 33.33);
    return fract((q.xxyz + q.yzzw) * q.zywx);
}

// Distance from p to segment a-b.
float sdseg(vec2 p, vec2 a, vec2 b)
{
    vec2 pa = p - a;
    vec2 ba = b - a;
    float h = clamp(dot(pa, ba) / max(dot(ba, ba), 0.000001), 0.0, 1.0);
    return length(pa - ba * h);
}

// Brightness of a line at distance dd: thin hot core plus a cheap rational glow.
float lineI(float dd)
{
    float lw = 0.011 * thick;
    return (1.0 - smoothstep(lw * 0.5, lw * 1.6, dd)) + glow * 0.3 / (1.0 + dd * dd * 2500.0);
}

// Smooth triangle wave in -1..1 (for the slow drift of the ship).
float triw(float x)
{
    float f = abs(fract(x) * 2.0 - 1.0);
    return (f * f * (3.0 - 2.0 * f)) * 2.0 - 1.0;
}

vec2 shippos(float t)
{
    return vec2(0.12 * triw(t * 0.06), 0.07 * triw(t * 0.045 + 0.3));
}

// Aim of firing slot j: xy = unit direction, z = random number used for the thrust decision.
vec3 aimh(float j)
{
    vec4 h = hash4(j * 1.37 + 3.0);
    vec2 v = normalize(h.xy * 2.0 - 1.0 + vec2(0.05, 0.03));
    return vec3(v, h.w);
}

// Radius value of polygon vertex k (0..5) from two triples.
float pick6(vec3 lo, vec3 hi, float k)
{
    return k < 0.5 ? lo.x : (k < 1.5 ? lo.y : (k < 2.5 ? lo.z : (k < 3.5 ? hi.x : (k < 4.5 ? hi.y : hi.z))));
}

vec4 render(vec2 uv)
{
    vec2 wv = vec2(u_aspect, 1.0);
    vec2 p = (uv * 2.0 - 1.0) * wv;
    float tm = u_time * speed;
    float bt = 1.0 - fract(u_beat);
    vec3 lc = hsv2rgb(vec3(hue, clamp((hue - 0.03) * 20.0, 0.0, 0.85), 1.0));
    float lit = 0.0;

    // Background stars: one jittered star per cell, some cells empty.
    float starI = 0.0;
    if (stars > 0.01)
    {
        vec2 sg = p * 9.0;
        vec2 scell = floor(sg);
        vec4 sh = hash4(scell.x + scell.y * 57.0 + 11.0);
        vec2 sd = fract(sg) - 0.5 - (sh.yz - 0.5) * 0.7;
        float tw = 0.35 + 0.65 * abs(fract(sh.w * 5.0 + u_time * 0.3) * 2.0 - 1.0);
        starI = step(sh.x, stars * 0.4) * (1.0 - smoothstep(0.0, 0.007, dot(sd, sd))) * tw;
    }

    // Rocks: each has its own cycle: intact until hit, then a burst, then a short gap, then it respawns elsewhere.
    float ssc = mix(1.25, 0.8, (rocks - 2.0) * 0.25);
    for (int i = 0; i < 6; i++)
    {
        float fi = float(i);
        if (fi > rocks - 0.5)
        {
            break;
        }
        float per = 8.0 + 1.3 * fi;
        float tl = tm + fi * 2.3;
        float ke = floor(tl / per);
        float lt = tl - ke * per;
        float hitt = per - 2.2;
        float n = fi * 11.31 + ke * 2.17 + 1.0;
        vec4 h = hash4(n);
        vec2 vel = (h.zw - 0.5) * 0.36;
        vel += sign(vel) * 0.04;
        vec2 cc = (h.xy * 2.0 - 1.0) * wv + vel * min(lt, hitt);
        vec2 d = mod(p - cc + wv, 2.0 * wv) - wv;
        float d2 = dot(d, d);
        if (lt < hitt)
        {
            if (d2 < 0.2)
            {
                vec4 g = hash4(n + 100.0);
                vec4 h2 = hash4(n + 200.0);
                float sz = (0.09 + 0.13 * g.x) * ssc * smoothstep(0.0, 0.5, lt);
                float rot = g.y * 6.2832 + (g.z - 0.5) * 1.4 * lt;
                float s6 = mod((atan(d.y, d.x) - rot) * 0.95493, 6.0);
                float i0 = floor(s6);
                float f6 = s6 - i0;
                vec3 lo = h2.xyz;
                vec3 hi = vec3(h2.w, g.w, fract(g.w * 17.3 + h2.x));
                float va = pick6(lo, hi, i0);
                float vb = pick6(lo, hi, mod(i0 + 1.0, 6.0));
                float rr = sz * (0.65 + 0.6 * mix(va, vb, f6));
                float dd = abs(sqrt(d2) - rr) * 0.85;
                lit += lineI(dd);
            }
        }
        else if (lt < hitt + 1.3)
        {
            if (d2 < 0.5)
            {
                float ba = lt - hitt;
                float fade = 1.0 - ba / 1.3;
                float bd = 1.0;
                for (int f = 0; f < 3; f++)
                {
                    vec4 hf = hash4(n + 31.0 + float(f) * 7.13);
                    vec2 fc = (hf.xy * 2.0 - 1.0) * 0.3 * ba;
                    vec2 ov = (hf.zw * 2.0 - 1.0) * 0.07 * ssc;
                    bd = min(bd, sdseg(d, fc - ov, fc + ov));
                }
                lit += lineI(bd) * fade;
                lit += max(1.0 - ba * 5.0, 0.0) * 0.8 / (1.0 + d2 * 80.0);
            }
        }
    }

    // Ship: turns toward a new random aim once per firing slot, thrusts during the turn, then fires two shots.
    float fp = 1.8 / frate;
    float slt = tm / fp;
    float sj = floor(slt);
    float ph = slt - sj;
    vec3 a0 = aimh(sj - 1.0);
    vec3 a1 = aimh(sj);
    float ts = smoothstep(0.0, 0.3, ph);
    vec2 hm = mix(a0.xy, a1.xy, ts) + 0.3 * (1.0 - dot(a0.xy, a1.xy)) * ts * (1.0 - ts) * vec2(-a0.y, a0.x);
    vec2 hd = normalize(hm);
    float thr = step(0.35, a1.z) * smoothstep(0.0, 0.1, ph) * (1.0 - smoothstep(0.3, 0.45, ph));
    vec2 q = p - shippos(tm);
    if (dot(q, q) < 0.05)
    {
        vec2 lq = vec2(dot(q, hd), dot(q, vec2(-hd.y, hd.x)));
        lq.y = abs(lq.y);
        float sdist = min(sdseg(lq, vec2(0.07, 0.0), vec2(-0.05, 0.045)), sdseg(lq, vec2(-0.05, 0.045), vec2(-0.03, 0.0)));
        lit += lineI(sdist);
        if (thr > 0.01)
        {
            float fk = fract(floor(u_time * 24.0) * 0.7548);
            float flen = thr * (0.03 + 0.05 * fk);
            lit += lineI(sdseg(lq, vec2(-0.04, 0.015), vec2(-0.04 - flen, 0.0))) * 0.9;
        }
    }

    // Shots: two per slot, short tracers flying along the aim of the slot that fired them.
    for (int k = 0; k < 2; k++)
    {
        float jk = sj - float(k);
        vec2 sdir = aimh(jk).xy;
        for (int m = 0; m < 2; m++)
        {
            float tf = (jk + 0.5 + 0.18 * float(m)) * fp;
            float age = tm - tf;
            if (age > 0.0 && age < 1.0)
            {
                vec2 head = shippos(tf) + sdir * (0.07 + 1.3 * age);
                lit += lineI(sdseg(p, head, head - sdir * 0.05)) * (1.0 - age) * 1.2;
            }
        }
    }

    vec3 col = lc * lit + lc * 0.35 * starI;
    col += vec3(0.5) * max(lit - 1.0, 0.0);
    col *= 1.0 + pulse * 0.6 * bt * bt;
    return vec4(clamp(col, 0.0, 1.0), 1.0);
}
