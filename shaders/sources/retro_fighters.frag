// @name Retro: duel
// @type source
// @scale 0.1667
// @filter nearest
// @param speed 0 3 1 Speed
// @param beatsync 0 1 1 Poses to beat
// @param palet 0 1 0 Palette
// @param pulse 0 1 0.5 Hit
// @param bg 0 1 0.5 Time of day
// @param zoom 1 2 1 Zoom in
// Side-view fighting game playing itself: two blocky martial artists on a wooden floor in front of a crowd, tiered towers and a striped setting sun; punches, kicks, blocks, recoils and jumps, hit sparks, energy bars and round pips.
// Stateless: 32 pose slots per round; hits fall on every 4th slot and the victim follows a Sturmian sequence, so the bars are a closed-form count; the other slots are noise-chosen blocks and jumps.
// Per pixel: 5 noise reads (2 slots, round, crowd, stars), 2 trig (final hue rotation), two 6-step loops over a const pose table; one sixth size (160x90).

// Pose table, facing right, feet at y = 0: per pose 6 rectangles (x0, y0, width, height) for head, torso, back arm, front arm, back leg, front leg.
// Poses: 0 stand, 1 step, 2 punch, 3 kick, 4 block, 5 hit recoil, 6 jump.
const ivec4 PT[42] = ivec4[42](
    ivec4(-1, 19, 5, 5), ivec4(-3, 10, 6, 9), ivec4(1, 16, 3, 2), ivec4(2, 14, 5, 2), ivec4(-4, 0, 2, 11), ivec4(2, 0, 2, 11),
    ivec4(0, 19, 5, 5), ivec4(-2, 10, 6, 9), ivec4(2, 16, 3, 2), ivec4(3, 14, 4, 2), ivec4(-2, 0, 2, 11), ivec4(3, 1, 2, 10),
    ivec4(0, 19, 5, 5), ivec4(-2, 10, 6, 9), ivec4(1, 15, 3, 2), ivec4(3, 16, 9, 2), ivec4(-3, 0, 2, 11), ivec4(3, 0, 2, 11),
    ivec4(-3, 19, 5, 5), ivec4(-4, 10, 6, 9), ivec4(-7, 15, 4, 2), ivec4(0, 16, 3, 2), ivec4(-3, 0, 2, 11), ivec4(1, 11, 11, 3),
    ivec4(-2, 19, 5, 5), ivec4(-3, 10, 6, 9), ivec4(2, 13, 2, 6), ivec4(4, 12, 2, 8), ivec4(-4, 0, 2, 11), ivec4(1, 0, 2, 11),
    ivec4(-5, 18, 5, 5), ivec4(-4, 9, 6, 9), ivec4(-7, 13, 3, 2), ivec4(1, 15, 2, 5), ivec4(-4, 0, 2, 10), ivec4(0, 0, 2, 10),
    ivec4(-1, 19, 5, 5), ivec4(-3, 10, 6, 9), ivec4(1, 16, 3, 2), ivec4(3, 17, 4, 2), ivec4(-4, 4, 2, 7), ivec4(1, 5, 3, 5)
);

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// a mod b for whole numbers stored in floats (robust against division rounding, works for negative a).
float imod(float a, float b)
{
    return a - b * floor((a + 0.5) / b);
}

float tri(float a)
{
    return abs(2.0 * fract(a) - 1.0);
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

// Event of slot sl (0..31 inside a round): x attacker (-1 none, 0 left, 1 right), y attack (0 punch, 1 kick),
// z outcome (0 blocked, 1 hit), w jumper (-1 none). Slot 0 is "ready", slot 31 the winner's jump.
// Every 4th slot is a hit; its victim is the loser when the Sturmian step floor((e+1)al+be) - floor(e al+be) is 1.
vec4 slotev(float sl, vec4 ns, float los, float al, float be)
{
    vec4 ev = vec4(-1.0, 0.0, 0.0, -1.0);
    float side = step(0.5, ns.r);
    float atk = step(0.5, ns.g);
    float m4 = imod(sl, 4.0);
    if (sl < 0.5)
    {
        return ev;
    }
    if (sl > 30.5)
    {
        ev.w = 1.0 - los;
        return ev;
    }
    if (m4 < 0.5)
    {
        float e = floor((sl + 0.5) / 4.0);
        float vv = floor((e + 1.0) * al + be) - floor(e * al + be);
        float vic = vv > 0.5 ? los : 1.0 - los;
        return vec4(1.0 - vic, atk, 1.0, -1.0);
    }
    if (m4 < 1.5 || (m4 > 2.5 && ns.b > 0.35))
    {
        return vec4(side, atk, 0.0, -1.0);
    }
    if (m4 > 1.5 && m4 < 2.5 && ns.b < 0.6)
    {
        ev.w = side;
    }
    return ev;
}

// Pose (x), forward shift (y) and lift (z) of fighter id in slot event ev at phase f; natk = attacker of the next slot.
vec3 poseof(float id, vec4 ev, float natk, float f, float sl, float los)
{
    float pose = 0.0;
    float dx = 0.0;
    float dy = 0.0;
    bool idle = true;
    if (abs(ev.x - id) < 0.1)
    {
        if (f < 0.45)
        {
            pose = 2.0 + ev.y;
            dx = 1.0;
        }
        idle = false;
    }
    else if (ev.x > -0.5)
    {
        if (ev.z > 0.5)
        {
            if (f < 0.6)
            {
                pose = 5.0;
                dx = f < 0.15 ? 0.0 : -2.0;
            }
        }
        else if (f < 0.5)
        {
            pose = 4.0;
        }
        idle = false;
    }
    if (abs(ev.w - id) < 0.1)
    {
        float g = (f - 0.05) / 0.8;
        if (g > 0.0 && g < 1.0)
        {
            pose = 6.0;
            dy = floor(72.0 * g * (1.0 - g));
        }
        idle = false;
    }
    else if (ev.w > -0.5 && sl < 30.5)
    {
        if (f < 0.6)
        {
            pose = 4.0;
        }
        idle = false;
    }
    if (sl > 30.5 && abs(id - los) < 0.1)
    {
        pose = 5.0;
        dx = -3.0;
        idle = false;
    }
    if (f >= 0.75 && abs(natk - id) < 0.1)
    {
        pose = 1.0;
        dx = 1.0;
    }
    else if (idle)
    {
        pose = fract(f * 2.0 + id * 0.5) < 0.5 ? 1.0 : 0.0;
    }
    return vec3(pose, dx, dy);
}

// Fighter pixel code at local position lp (x forward, y up from the feet). kind 0 = left fighter (hair), 1 = right (headband).
// Codes: 0 none, 1 skin, 2 gi, 3 belt, 4 hair, 5 eye, 6 accent (gloves, headband), 7 trousers, 8 feet.
float fighter(vec2 lp, int pose, float kind)
{
    float code = 0.0;
    if (lp.x < -8.5 || lp.x > 12.5 || lp.y < -0.5 || lp.y > 24.5)
    {
        return 0.0;
    }
    for (int p = 0; p < 6; p++)
    {
        ivec4 rc = PT[pose * 6 + p];
        vec2 q = lp - vec2(float(rc.x), float(rc.y));
        vec2 sz = vec2(float(rc.z), float(rc.w));
        if (q.x > -0.5 && q.y > -0.5 && q.x < sz.x - 0.5 && q.y < sz.y - 0.5)
        {
            if (p == 0)
            {
                code = 1.0;
                if (kind < 0.5)
                {
                    if (q.y > 3.5 || (q.y > 2.5 && q.x < 1.5))
                    {
                        code = 4.0;
                    }
                }
                else if (q.y > 2.5 && q.y < 3.5)
                {
                    code = 6.0;
                }
                if (abs(q.x - 3.0) < 0.5 && abs(q.y - 2.0) < 0.5)
                {
                    code = 5.0;
                }
            }
            else if (p == 1)
            {
                code = 2.0;
                if (q.y < 1.5)
                {
                    code = 3.0;
                }
                if (q.y > sz.y - 1.5 && q.x > 1.5 && q.x < 3.5)
                {
                    code = 1.0;
                }
            }
            else if (p < 4)
            {
                code = 1.0;
                bool back = rc.x + rc.z <= -3;
                bool fist = sz.x >= sz.y ? (back ? q.x < 1.5 : q.x > sz.x - 2.5) : q.y > sz.y - 2.5;
                if (fist)
                {
                    code = 6.0;
                }
            }
            else
            {
                code = 7.0;
                bool foot = sz.x > sz.y ? q.x > sz.x - 1.5 : q.y < 0.5;
                if (foot)
                {
                    code = 8.0;
                }
            }
        }
    }
    return code;
}

vec3 fcolour(float code, float kind)
{
    vec3 skin = kind < 0.5 ? vec3(0.96, 0.74, 0.56) : vec3(0.72, 0.48, 0.32);
    vec3 gi = kind < 0.5 ? vec3(0.93, 0.93, 0.88) : vec3(0.2, 0.38, 0.9);
    vec3 acc = kind < 0.5 ? vec3(0.9, 0.15, 0.12) : vec3(1.0, 0.82, 0.15);
    if (code < 1.5)
    {
        return skin;
    }
    if (code < 2.5)
    {
        return gi;
    }
    if (code < 3.5)
    {
        return kind < 0.5 ? vec3(0.08, 0.08, 0.1) : acc;
    }
    if (code < 4.5)
    {
        return vec3(0.16, 0.1, 0.07);
    }
    if (code < 5.5)
    {
        return vec3(0.05, 0.04, 0.06);
    }
    if (code < 6.5)
    {
        return acc;
    }
    if (code < 7.5)
    {
        return gi * 0.82;
    }
    return kind < 0.5 ? vec3(0.25, 0.15, 0.1) : skin * 0.8;
}

// Tiered tower silhouette of our own design: 4 tiers with flared eaves and upturned tips, then a spire. 1 wall/roof, 2 window.
float tower(vec2 p, float tx, float by)
{
    float dx = abs(p.x - tx);
    float ly = p.y - by;
    if (ly < 0.0 || ly > 27.5)
    {
        return 0.0;
    }
    float ti = floor(ly / 6.0);
    float lt = ly - ti * 6.0;
    if (ti > 3.5)
    {
        return dx < 0.5 ? 1.0 : 0.0;
    }
    float bw = 5.0 - ti;
    if (lt > 4.5)
    {
        return (dx < bw + 0.5 || abs(dx - (bw + 2.0)) < 0.5) ? 1.0 : 0.0;
    }
    if (lt > 3.5)
    {
        return dx < bw + 2.5 ? 1.0 : 0.0;
    }
    if (dx < bw - 0.5)
    {
        return (dx < 0.5 && lt > 0.5 && lt < 2.5) ? 2.0 : 1.0;
    }
    return 0.0;
}

vec4 render(vec2 uv)
{
    vec2 vp = floor(uv * u_res);
    float vw = u_res.x;
    float vh = u_res.y;
    float bt = 1.0 - fract(u_beat);

    // Scene grid: whole-number zoom anchored at the bottom centre.
    float z = floor(clamp(zoom, 1.0, 2.0) + 0.5);
    float sw = floor(vw / z);
    float shh = floor(vh / z);
    float ox = floor((vw - sw * z) * 0.5);
    vec2 sp = vec2(floor((vp.x - ox) / z), floor(vp.y / z));
    vec2 spc = sp + 0.5;
    float fy = floor(shh * 0.15);

    // Slot clock: beats or half seconds; 32 slots per round, 3 rounds per match (shown as pips).
    float sc = speed * (beatsync > 0.5 ? u_beat : u_time * 2.0);
    float ks = floor(sc);
    float f = sc - ks;
    float rd = floor((ks + 0.5) / 32.0);
    float sl = ks - rd * 32.0;
    vec4 nr = noise((vec2(rd, 70.0) + 0.5) / 256.0);
    float los = step(0.5, nr.r);
    float al = 0.62 + 0.2 * nr.g;
    float be = 0.999 * nr.b;
    vec4 ns = noise((vec2(ks, 80.0) + 0.5) / 256.0);
    vec4 nn = noise((vec2(ks + 1.0, 80.0) + 0.5) / 256.0);
    vec4 ev = slotev(sl, ns, los, al, be);
    vec4 evn = slotev(imod(sl + 1.0, 32.0), nn, los, al, be);
    bool hitnow = ev.x > -0.5 && ev.z > 0.5;

    // Energy: closed-form count of the hits already landed this round.
    float q = sl + step(0.1, f);
    float ecount = clamp(floor((q - 0.5) / 4.0), 0.0, 7.0);
    float hl = floor((ecount + 1.0) * al + be) - floor(al + be);
    float hw = ecount - hl;
    float dmg = 0.15;
    float enl = max(1.0 - hl * dmg, 0.0);
    float enw = max(1.0 - hw * dmg, 0.0);
    if (sl > 30.5)
    {
        enl *= max(1.0 - f * 2.5, 0.0);
    }
    float ena = los < 0.5 ? enl : enw;
    float enb = los < 0.5 ? enw : enl;

    // Sky: day, sunset and night palettes.
    float wd = clamp(1.0 - 2.0 * bg, 0.0, 1.0);
    float wn = clamp(2.0 * bg - 1.0, 0.0, 1.0);
    float ws = 1.0 - wd - wn;
    vec3 skyt = vec3(0.25, 0.55, 0.95) * wd + vec3(0.3, 0.12, 0.45) * ws + vec3(0.02, 0.02, 0.1) * wn;
    vec3 skyb = vec3(0.7, 0.88, 1.0) * wd + vec3(1.0, 0.55, 0.25) * ws + vec3(0.1, 0.08, 0.25) * wn;
    float hy = clamp((sp.y - fy) / max(shh - fy, 1.0), 0.0, 1.0);
    float band = floor(hy * 7.0 + 0.5 * imod(sp.x + sp.y, 2.0)) / 7.0;
    vec3 col = mix(skyb, skyt, band);
    float stn = noise(spc / 256.0).r;
    col = mix(col, vec3(0.9, 0.9, 1.0), step(0.985, stn) * wn * step(0.3, hy));

    // Sun (striped while low) or moon.
    vec2 sund = spc - vec2(floor(sw * 0.7), fy + floor((shh - fy) * 0.35));
    if (dot(sund, sund) < 121.0)
    {
        bool gap = sund.y < 0.0 && imod(sp.y, 3.0) < 0.5 && wn < 0.5;
        if (!gap)
        {
            vec3 sunc = mix(vec3(1.0, 0.9, 0.3), vec3(1.0, 0.3, 0.45), clamp(0.5 - sund.y / 22.0, 0.0, 1.0));
            col = vec3(1.0, 1.0, 0.85) * wd + sunc * ws + vec3(0.9, 0.92, 1.0) * wn;
        }
    }

    // Far hills, then two towers.
    float mh = fy + 4.0 + floor(10.0 * tri(sp.x / sw * 1.7 + 0.15) * (0.6 + 0.4 * tri(sp.x / sw * 4.3)));
    vec3 sil = mix(skyb, vec3(0.05, 0.03, 0.08), 0.55 + 0.3 * wn);
    if (sp.y < mh)
    {
        col = sil;
    }
    float tw = max(tower(sp, floor(sw * 0.16), fy + 4.0), tower(sp, floor(sw * 0.88), fy + 1.0));
    if (tw > 0.5)
    {
        col = sil * 0.6;
        if (tw > 1.5)
        {
            col = mix(sil * 0.6, vec3(1.0, 0.8, 0.35), 1.0 - wd);
        }
    }

    // Crowd: a rail, then two rows of heads that bob on the beat.
    float cy = sp.y - fy;
    if (cy >= 0.0 && cy < 7.0)
    {
        col = vec3(0.12, 0.1, 0.14) * (0.6 + 0.6 * wd);
        float rowi = step(3.5, cy);
        float xx = sp.x + rowi * 1.0;
        float cx3 = floor(xx / 3.0);
        float lx3 = xx - cx3 * 3.0;
        vec4 nc = noise((vec2(cx3, 90.0 + rowi) + 0.5) / 256.0);
        float bob = step(0.5, nc.b) * step(0.55, bt) * step(0.05, pulse);
        float hy0 = rowi * 3.0 + 1.0 + bob;
        if (nc.g < 0.85 && lx3 < 1.5 && cy >= hy0 && cy < hy0 + 2.0)
        {
            col = hsv2rgb(vec3(nc.r, 0.5, 0.8 - 0.25 * rowi)) * (0.55 + 0.45 * wd);
        }
        if (cy < 0.5)
        {
            col = vec3(0.75, 0.6, 0.3);
        }
    }

    // Wooden floor with planks.
    if (sp.y < fy)
    {
        col = vec3(0.55, 0.36, 0.2) * (0.75 + 0.3 * sp.y / max(fy, 1.0)) * (0.65 + 0.35 * wd + 0.2 * ws);
        if (imod(sp.y, 3.0) < 0.5)
        {
            col *= 0.85;
        }
        if (imod(sp.x + floor(sp.y / 3.0) * 7.0, 18.0) < 0.5)
        {
            col *= 0.8;
        }
    }

    // Fighters: positions drift slowly around the centre; B is mirrored and stands 15 px to the right.
    float natk = f >= 0.75 ? evn.x : -1.0;
    vec3 pa = poseof(0.0, ev, natk, f, sl, los);
    vec3 pb = poseof(1.0, ev, natk, f, sl, los);
    float drift = floor(10.0 * (tri(u_time * speed * 0.023) - 0.5));
    float cx = floor(sw * 0.5) + drift;
    float bxa = cx - 8.0 + pa.y;
    float bxb = cx + 7.0 - pb.y;
    float base = fy - 4.0;
    float bya = base + pa.z;
    float byb = base + pb.z;

    // Shadows on the floor.
    vec2 sha = vec2((spc.x - bxa - 0.5) / 7.0, (spc.y - base) / 1.6);
    vec2 shb = vec2((spc.x - bxb + 0.5) / 7.0, (spc.y - base) / 1.6);
    if (dot(sha, sha) < 1.0 || dot(shb, shb) < 1.0)
    {
        col *= 0.55;
    }

    int poa = int(pa.x + 0.5);
    int pob = int(pb.x + 0.5);
    float cfa = fighter(vec2(sp.x - bxa, sp.y - bya), poa, 0.0);
    float cfb = fighter(vec2(bxb - 1.0 - sp.x, sp.y - byb), pob, 1.0);
    vec3 fca = fcolour(cfa, 0.0);
    vec3 fcb = fcolour(cfb, 1.0);
    float vic = hitnow ? 1.0 - ev.x : -1.0;
    if (f < 0.12 && vic > -0.5)
    {
        float hf = step(0.5, fract(f * 40.0));
        fca = abs(vic) < 0.1 ? mix(fca, vec3(1.0), hf) : fca;
        fcb = abs(vic - 1.0) < 0.1 ? mix(fcb, vec3(1.0), hf) : fcb;
    }
    if (ev.x > 0.5)
    {
        col = cfa > 0.5 ? fca : col;
        col = cfb > 0.5 ? fcb : col;
    }
    else
    {
        col = cfb > 0.5 ? fcb : col;
        col = cfa > 0.5 ? fca : col;
    }

    // Hit spark at the tip of the fist or foot: a growing star, hot colours on a hit, cold on a block.
    if (ev.x > -0.5 && f < 0.3)
    {
        float tipy = (ev.x > 0.5 ? byb : bya) + (ev.y > 0.5 ? 12.0 : 16.0);
        float tipx = ev.x > 0.5 ? bxb - 13.0 : bxa + 12.0;
        vec2 ad = abs(sp - vec2(tipx, tipy));
        float m = max(ad.x, ad.y);
        float sr = min(1.0 + floor(f * 14.0), 3.0) + floor(pulse * bt * 2.0);
        bool ray = ad.x < 0.5 || ad.y < 0.5 || abs(ad.x - ad.y) < 0.5;
        if (ray && m < sr + 0.5 && m > sr - 2.5)
        {
            float fl = step(0.5, fract(u_time * 12.0));
            vec3 hot = mix(vec3(1.0, 0.95, 0.5), vec3(1.0, 0.45, 0.1), fl);
            vec3 cold = mix(vec3(1.0), vec3(0.4, 0.85, 1.0), fl);
            col = (ev.z > 0.5 ? hot : cold) * (1.0 + 0.5 * pulse * bt);
        }
    }

    // Screen flash on a landed hit and at the knockout.
    if ((hitnow && f < 0.08) || (sl > 30.5 && f < 0.1))
    {
        col = mix(col, vec3(1.0), 0.35 * pulse * (0.5 + 0.5 * bt));
    }

    // HUD at native resolution: two energy bars with frames and the round pips between them.
    float hb = vh - 8.0;
    float hly = vp.y - hb;
    if (hly >= 0.0 && hly < 5.0)
    {
        float cxh = floor(vw * 0.5);
        float xa0 = 4.0;
        float xa1 = cxh - 9.0;
        float xb0 = cxh + 8.0;
        float xb1 = vw - 5.0;
        float lb = xa1 - xa0 - 1.0;
        bool ina = vp.x >= xa0 && vp.x <= xa1;
        bool inb = vp.x >= xb0 && vp.x <= xb1;
        if (ina || inb)
        {
            bool frame = hly < 0.5 || hly > 3.5 || abs(vp.x - xa0) < 0.5 || abs(vp.x - xa1) < 0.5 || abs(vp.x - xb0) < 0.5 || abs(vp.x - xb1) < 0.5;
            float en = ina ? ena : enb;
            float pos = ina ? (vp.x - xa0 - 1.0) / lb : (xb1 - 1.0 - vp.x) / lb;
            col = vec3(0.3, 0.03, 0.05);
            if (pos < en)
            {
                col = en > 0.3 ? vec3(1.0, 0.85, 0.1) : vec3(1.0, 0.3, 0.1);
            }
            float me = ina ? 0.0 : 1.0;
            if (hitnow && abs(vic - me) < 0.1 && f > 0.1 && f < 0.45 && pos >= en && pos < en + dmg && fract(f * 16.0) < 0.5)
            {
                col = vec3(1.0);
            }
            if (frame)
            {
                col = vec3(0.9, 0.9, 0.95);
            }
        }
        float rn = imod(rd, 3.0) + 1.0;
        float pxo = vp.x - (cxh - 5.0);
        float pi3 = floor(pxo / 4.0);
        if (pxo >= 0.0 && pi3 < 2.5 && pxo - pi3 * 4.0 < 1.5 && hly > 0.5 && hly < 2.5)
        {
            col = pi3 < rn - 0.5 ? vec3(1.0, 0.85, 0.2) : vec3(0.3, 0.3, 0.35);
        }
    }

    col = huerot(clamp(col, 0.0, 1.0), palet);
    col = floor(clamp(col, 0.0, 1.0) * 15.0 + 0.5) / 15.0;
    return vec4(col, 1.0);
}
