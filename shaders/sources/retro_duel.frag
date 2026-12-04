// @name Retro: paddle duel
// @type source
// @scale 0.1667
// @filter nearest
// @param speed 0 3 1 Speed
// @param palet 0 1 0 Palette
// @param trail 0 1 0.6 Ball trail
// @param balls 1 3 1 Ball count
// @param glow 0 1 0.5 CRT glow and rows
// @param tilt 0 1 0 Table tilt
// @param pulse 0 1 0.5 Hit
// Two-bat table game seen from above, played by two lagging AIs: dashed centre line, walls with open goals, a ball with a short trail that speeds up during the rally, a miss with a screen flash, block score digits and a new serve. Optional extra balls and a tilted table.
// Stateless: every rally has a fixed length; its ball is a triangle wave in x and y over an accelerating phase, the number of hits is set so the loser chosen by a Beatty sequence misses (that also gives the score in closed form).
// Per pixel: one noise read, two trig calls (palette), one sqrt, at most 12 short triangle-wave ball evaluations; one sixth size (160x90).

// 3x5 digits, 7-segment style. Bit (row * 3 + 2 - col), row 0 = bottom, col 0 = left.
const int FONT[10] = int[10](31599, 4681, 29671, 29647, 23497, 31183, 31215, 29257, 31727, 31695);

// Rotate a colour around the grey axis; cs = (cos, sin) of the angle.
vec3 hrot(vec3 c, vec2 cs)
{
    vec3 k = vec3(0.57735);
    return c * cs.x + cross(k, c) * cs.y + k * dot(k, c) * (1.0 - cs.x);
}

// Triangle wave 0..1..0 with period 1: 0 at a = 0.5 (left bat), 1 at whole numbers (right bat).
float tri(float a)
{
    return abs(2.0 * fract(a) - 1.0);
}

// 1.0 when pixel q lies inside the box of size s whose lower-left pixel is o.
float inbox(vec2 q, vec2 o, vec2 s)
{
    vec2 d = q - o;
    return step(0.0, d.x) * step(d.x, s.x - 1.0) * step(0.0, d.y) * step(d.y, s.y - 1.0);
}

// Lower-left pixel of a ball with x phase ax and y phase ay. Up to phase amiss it bounces between lo.x and hi.x;
// after it, it keeps flying straight out through the goal it reached.
vec2 ballxy(float ax, float ay, float amiss, vec2 lo, vec2 hi)
{
    float e = step(0.5, tri(amiss));
    float xx = tri(min(ax, amiss)) + (2.0 * e - 1.0) * 2.0 * max(ax - amiss, 0.0);
    return floor(lo + (hi - lo) * vec2(xx, tri(ay)));
}

// 1.0 when local pixel l (from the lower-left corner of the number) is lit in the two-digit number val; leading zero hidden.
float numpx(vec2 l, float val, float ds)
{
    if (l.x < 0.0 || l.y < 0.0 || l.x >= 7.0 * ds || l.y >= 5.0 * ds)
    {
        return 0.0;
    }
    float slot = floor((l.x + 0.5) / (4.0 * ds));
    float cx = floor((l.x - slot * 4.0 * ds + 0.5) / ds);
    if (cx > 2.5)
    {
        return 0.0;
    }
    float row = floor((l.y + 0.5) / ds);
    int iv = int(val + 0.5);
    bool tens = slot < 0.5;
    if (tens && iv < 10)
    {
        return 0.0;
    }
    int dg = tens ? (iv / 10) % 10 : iv % 10;
    int bit = int(row + 0.5) * 3 + (2 - int(cx + 0.5));
    return float((FONT[dg] >> bit) & 1);
}

vec4 render(vec2 uv)
{
    float W = u_res.x;
    float H = u_res.y;
    vec2 vp = floor(uv * u_res);
    float bt = 1.0 - fract(u_beat);
    float pl = pulse * bt * bt;

    // Tilt: the far (top) end of the table gets narrower and its rows denser. tilt = 0 maps every pixel to itself.
    float yn = (vp.y + 0.5) / H;
    float xn = (vp.x + 0.5) / W - 0.5;
    float kt = 0.35 * tilt;
    float yf = yn * (1.0 - kt) + kt * yn * yn;
    float xf = xn * (1.0 + tilt * (0.08 + 0.6 * yf));
    vec2 p = floor(vec2((xf + 0.5) * W, yf * H));

    // Layout in game pixels.
    float ft = max(floor(H / 45.0), 1.0);
    float bw = max(floor(W / 80.0), 1.0);
    float bh = max(floor(H * 0.17), 5.0);
    float bs = max(floor(H / 45.0), 1.0);
    float xl = max(floor(W * 0.04), 2.0);
    float xr = W - xl - bw;
    float ylo = 1.0 + ft;
    float yhi = H - 1.0 - ft - bs;
    vec2 lo = vec2(xl + bw, ylo);
    vec2 hi = vec2(xr - bs, yhi);

    // Rallies of fixed length RL: serve TS, play TM (ends exactly at the miss), then the ball flies out and the point is given.
    const float TS = 0.9;
    const float TM = 6.5;
    const float RL = 9.0;
    float tg = u_time * speed;
    float rd = floor(tg / RL);
    float tr = tg - rd * RL;
    float mt = floor(rd / 16.0);
    float r = rd - mt * 16.0;

    // Score: rally r is won by the left player when floor((r + 1 + c) * g) - floor((r + c) * g) = 1, so the left
    // score after r rallies is a single floor difference. Every other match the sides swap.
    const float GR = 0.618034;
    float c0 = mt * 5.0 + 3.0;
    float sb0 = floor(c0 * GR);
    float sl0 = floor((r + c0) * GR) - sb0;
    float sl1 = floor((r + 1.0 + c0) * GR) - sb0;
    if (mod(mt, 2.0) > 0.5)
    {
        sl0 = r - sl0;
        sl1 = r + 1.0 - sl1;
    }
    float lwin = sl1 - sl0;
    float lose = 1.0 - lwin;

    // This rally: serve direction alternates; nh hits, chosen so the last bounce edge is the loser's side.
    // Phase a runs from p0 (ball in the middle) to am (ball at the loser's bat) in TM seconds, accelerating.
    vec4 nz = noise((vec2(mod(rd, 256.0), 7.0) + 0.5) / 256.0);
    float sd = mod(r, 2.0);
    float p0 = 0.25 + 0.5 * sd;
    float nb = 3.0 + floor(nz.r * 6.99);
    float nh = nb + mod(sd + nb + 1.0 - lose, 2.0);
    float am = p0 + 0.25 + 0.5 * nh;
    float acc = 0.04 + 0.12 * nz.a;
    float v0 = (am - p0) / (TM + acc * TM * TM);
    float tp = max(tr - TS, 0.0);
    float a = p0 + v0 * (tp + acc * tp * tp);
    float q0 = nz.g;
    float ry = 0.27 + 0.4 * nz.b;
    float tmiss = tp - TM;

    // Bats follow the ball a little late, more closely the nearer it is; near the end the loser drifts the wrong way.
    const float LAG = 0.035;
    vec2 bq = ballxy(a - LAG, q0 + ry * (a - LAG - p0), am, lo, hi);
    float xnb = clamp((bq.x - lo.x) / max(hi.x - lo.x, 1.0), 0.0, 1.0);
    float ymid = (ylo + yhi) * 0.5;
    float ymiss = tri(q0 + ry * (am - p0));
    float ramp = clamp((a - am + 0.3) / 0.2, 0.0, 1.0);
    float away = (ymiss < 0.5 ? 1.0 : -1.0) * (bh * 0.5 + bs + 4.0) * ramp;
    float tyl = mix(ymid, bq.y, clamp(1.25 - 1.5 * xnb, 0.0, 1.0)) + away * lose;
    float tyr = mix(ymid, bq.y, clamp(1.5 * xnb - 0.25, 0.0, 1.0)) + away * lwin;
    float bymax = H - 1.0 - ft - bh;
    float byl = clamp(floor(tyl + bs * 0.5 - bh * 0.5), ylo, bymax);
    float byr = clamp(floor(tyr + bs * 0.5 - bh * 0.5), ylo, bymax);

    // Point given a moment after the miss: flash, the scorer's digits blink.
    float scored = step(0.15, tmiss);
    float fl = scored * max(1.0 - (tmiss - 0.15) * 2.2, 0.0);
    float sl = mix(sl0, sl1, scored);
    float sr = r + scored - sl;

    vec3 lc = vec3(0.45, 1.0, 0.7) * (0.75 + 0.45 * pl);
    vec3 col = vec3(0.0, 0.01, 0.015);
    if (p.x >= 0.0 && p.x < W && p.y >= 0.0 && p.y < H)
    {
        col = vec3(0.015, 0.05, 0.04) + lc * 0.04 * glow;

        // Walls top and bottom, short posts at the corners (the goals stay open), dashed centre line.
        bool wall = (p.y >= 1.0 && p.y < 1.0 + ft) || (p.y >= H - 1.0 - ft && p.y < H - 1.0);
        float post = floor(H * 0.2);
        bool side = (p.x >= 1.0 && p.x < 1.0 + ft) || (p.x >= W - 1.0 - ft && p.x < W - 1.0);
        side = side && p.y >= 1.0 && p.y < H - 1.0 && (p.y < ylo + post || p.y >= H - 1.0 - ft - post);
        float cx0 = floor(W * 0.5 - ft * 0.5);
        float dl = max(floor(H / 30.0), 2.0);
        bool ctr = p.x >= cx0 && p.x < cx0 + ft && p.y >= ylo && p.y < H - 1.0 - ft && mod(p.y - ylo, 2.0 * dl) < dl;
        if (wall || side || ctr)
        {
            col = lc;
        }

        // Score digits either side of the centre line.
        float ds = max(floor(H / 30.0), 1.0);
        float dy = H - 1.0 - ft - 7.0 * ds;
        bool lhalf = p.x < W * 0.5;
        float cxm = floor(W * 0.5);
        vec2 dorg = lhalf ? vec2(cxm - 10.0 * ds, dy) : vec2(cxm + 3.0 * ds - (sr < 9.5 ? 4.0 * ds : 0.0), dy);
        float on = numpx(p - dorg, lhalf ? sl : sr, ds);
        float blink = scored * step(tmiss, 1.0) * step(0.5, fract(tmiss * 5.0));
        on *= 1.0 - blink * (lhalf ? lwin : lose);
        col = mix(col, lc, on);

        // Bats.
        col = mix(col, vec3(0.4, 0.9, 1.0) * (1.0 + 0.3 * pl), inbox(p, vec2(xl, byl), vec2(bw, bh)));
        col = mix(col, vec3(1.0, 0.8, 0.4) * (1.0 + 0.3 * pl), inbox(p, vec2(xr, byr), vec2(bw, bh)));

        // Balls: the rally ball (blinks while waiting for the serve) and up to two extra balls during play,
        // each with three trail copies at earlier phases.
        float nbl = floor(balls + 0.5);
        float sp = (bs + 1.0) / (2.0 * max(hi.x - lo.x, 1.0)) * (0.4 + 0.8 * trail);
        float play = step(TS, tr);
        float sv = max(play, step(0.5, fract(tr * 4.0)));
        float live = play * step(tp, TM);
        vec3 bc = vec3(1.0, 1.0, 0.92);
        vec3 tc = vec3(0.55, 1.0, 0.8);
        vec2 bp = vec2(-100.0);
        for (int j = 0; j < 3; j++)
        {
            float fj = float(j);
            if (fj > nbl - 0.5)
            {
                break;
            }
            float vis = j == 0 ? sv : live;
            for (int k = 3; k >= 0; k--)
            {
                float fk = float(k);
                float aa = a - sp * fk;
                float ax = aa;
                float ay = q0 + ry * (aa - p0);
                float amj = am;
                if (j > 0)
                {
                    ax = p0 + 0.5 * fj + (aa - p0) * (1.0 + 0.19 * fj);
                    ay = q0 + 0.37 * fj + (aa - p0) * ry * (1.0 + 0.23 * fj);
                    amj = 1.0e5;
                }
                vec2 pos = ballxy(ax, ay, amj, lo, hi);
                if (j == 0 && k == 0)
                {
                    bp = pos;
                }
                float al = k == 0 ? 1.0 : trail * (1.0 - 0.22 * fk) * 0.8 * play;
                col = mix(col, k == 0 ? bc : tc, al * vis * inbox(p, pos, vec2(bs)));
            }
        }

        // Phosphor halo around the rally ball, swelling on the beat.
        vec2 dv = p + 0.5 - (bp + bs * 0.5);
        float halo = glow * 0.5 * max(1.0 - length(dv) / (3.0 + 3.0 * bs * (0.6 + pl)), 0.0) * sv;
        col += bc * halo * 0.6;

        // Miss flash.
        col = mix(col, vec3(0.85, 1.0, 0.9), fl * 0.6);
    }

    // Scanlines on the real pixel rows.
    col *= 1.0 - 0.3 * glow * mod(vp.y, 2.0);

    // Palette: rotate the hue, then squeeze every channel to 16 levels.
    float ha = palet * 6.2831853;
    col = hrot(clamp(col, 0.0, 1.0), vec2(cos(ha), sin(ha)));
    col = floor(clamp(col, 0.0, 1.0) * 15.0 + 0.5) / 15.0;
    return vec4(col, 1.0);
}
