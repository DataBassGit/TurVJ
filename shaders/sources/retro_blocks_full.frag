// @name Retro: full-screen blocks
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 4 1 Speed
// @param beatsync 0 1 0 Step per beat
// @param palet 0 1 0 Palette
// @param bstyle 0 3 0 Block style
// @param zoom 2 8 3 Width (x10 columns)
// @param flashs 0 1 0.7 Row flash
// @param ghost 0 1 0.5 Shadow + trail
// A falling-block puzzle that plays itself without any state. Time runs in ticks; every 88 ticks one 9x4 band
// (one of six hand-checked tetromino tilings, drop order verified, mirrored at random) is built piece by piece
// on top of K finished bands, then a vertical bar drops into the side column that is always kept open, the
// bottom four rows flash and clear, and everything above moves down by four rows. Fullscreen tiles 10-wide wells.
// Per pixel: two table lookups for the cell's owner piece and its lock tick, one mask test for the falling piece
// (plus ghost or a 4-step drop trail), 2-3 noise reads, no trig; quarter size, hard pixels.

// Six tilings of the 9x4 band: per row, the owner piece (0..8, which is also its drop order) of each cell, base 9.
// The same code as retro_blocks.frag with the full-screen mode fixed on: no well, no frame, no score.
#define fullscr 1.0

const int TROW[24] = int[24](
    140221, 25118758, 242484991, 247533406,
    43061574, 45838425, 69965430, 86092611,
    96899419, 192562530, 209601816, 209623947,
    96249900, 110601969, 112990443, 338974064,
    91473465, 98641047, 356941380, 387353964,
    96256704, 269152196, 289366961, 301321123);
// Per piece: type + 8 * rotation + 32 * (box x + 4) + 512 * (box y + 4).
const int TPC[54] = int[54](
    1861, 2177, 2314, 1733, 2243, 2892, 3378, 2694, 2720,
    1829, 2376, 1763, 1670, 2210, 2866, 3201, 2756, 2816,
    1733, 1667, 1862, 2280, 2942, 2770, 2666, 3393, 2720,
    1733, 2337, 2430, 1667, 2764, 2870, 2709, 2848, 2688,
    1698, 1280, 2379, 2120, 2244, 2849, 2702, 3314, 3414,
    2216, 1798, 1860, 1669, 2834, 2689, 2938, 3222, 2816);
// Shapes I O T S Z L J in their spawn orientation, bit y * 4 + x of a 4x4 box (y up).
const int PMASK[7] = int[7](3840, 51, 624, 1584, 864, 1136, 368);
// 3x5 digits, bit row * 3 + column, row 0 at the bottom.
const int FONT[10] = int[10](31599, 9879, 31183, 31207, 23524, 29671, 29679, 31012, 31727, 31719);

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 rn4(vec2 p)
{
    return noise((p + 0.5) / 256.0);
}

// Rotation box size of a piece type.
int boxn(int t)
{
    return t == 0 ? 4 : (t == 1 ? 2 : 3);
}

// Is box-local cell q covered by piece type t turned r quarter turns clockwise?
bool inpiece(int t, int r, ivec2 q)
{
    int n = boxn(t);
    if (q.x < 0 || q.y < 0 || q.x >= n || q.y >= n)
    {
        return false;
    }
    for (int i = 0; i < 3; i++)
    {
        if (i < r)
        {
            q = ivec2(n - 1 - q.y, q.x);
        }
    }
    return ((PMASK[t] >> (q.y * 4 + q.x)) & 1) == 1;
}

// Owner piece of cell (rx, ly) of tiling tid.
int ownerat(int tid, int rx, int ly)
{
    int v = TROW[tid * 4 + ly];
    for (int i = 0; i < 8; i++)
    {
        if (i < rx)
        {
            v /= 9;
        }
    }
    return v % 9;
}

// Colour of a piece type; a mirrored piece swaps S/Z and L/J so the colour follows the visible shape.
vec3 blockcol(int t, bool mir)
{
    int d = t;
    if (mir && t >= 3)
    {
        d = (t & 1) == 1 ? t + 1 : t - 1;
    }
    float h = 0.64;
    if (d == 0)
    {
        h = 0.5;
    }
    else if (d == 1)
    {
        h = 0.15;
    }
    else if (d == 2)
    {
        h = 0.8;
    }
    else if (d == 3)
    {
        h = 0.33;
    }
    else if (d == 4)
    {
        h = 0.0;
    }
    else if (d == 5)
    {
        h = 0.08;
    }
    float sh = min(palet, 0.7) / 0.7;
    float mono = clamp((palet - 0.7) / 0.3, 0.0, 1.0);
    float hh = mix(fract(h + sh), 0.3, mono);
    return hsv2rgb(vec3(hh, mix(0.78, 0.18, mono), mix(0.95, 0.5 + 0.075 * float(d), mono)));
}

// 1 on the border band of a cell (f is the position inside the cell, bw the band width in cell units).
float rimof(vec2 f, float bw)
{
    return max(max(step(f.x, bw), step(1.0 - bw, f.x)), max(step(f.y, bw), step(1.0 - bw, f.y)));
}

// Block look: bevel (0) -> flat (1) -> outline (2) -> glow (3).
vec3 shade(vec3 c, vec2 f, float cs)
{
    float bw = max(floor(cs * 0.16), 1.0) / cs;
    float e1 = 1.0 / cs;
    float dark = max(step(1.0 - bw, f.x), step(f.y, bw));
    float lite = (1.0 - dark) * max(step(f.x, bw), step(1.0 - bw, f.y));
    float shine = step(abs(f.x - 2.5 * bw), 0.5 * bw) * step(abs(f.y - 1.0 + 2.5 * bw), 0.5 * bw);
    vec3 bev = c * (1.0 + 0.5 * lite - 0.5 * dark) + 0.14 * lite + 0.35 * shine;
    float edge = max(step(f.x, e1), step(f.y, e1));
    vec3 fl = c * (1.0 - 0.65 * edge);
    vec3 ol = mix(c * 0.1, c * 1.15 + 0.05, rimof(f, bw));
    vec2 dd = f - 0.5;
    float r2 = dot(dd, dd);
    vec3 glw = c * clamp(1.6 - 3.0 * r2, 0.2, 1.6) + 0.5 * max(0.0, 1.0 - r2 * 14.0);
    float st = clamp(bstyle, 0.0, 3.0);
    if (st < 1.0)
    {
        return mix(bev, fl, st);
    }
    if (st < 2.0)
    {
        return mix(fl, ol, st - 1.0);
    }
    return mix(ol, glw, st - 2.0);
}

// nd digits of value, 3x5 dots of dp pixels, centred at cen (pixels). Returns 1 on a lit dot.
float digits(vec2 p, vec2 cen, int value, int nd, float dp)
{
    float wdt = (float(nd) * 4.0 - 1.0) * dp;
    vec2 q = floor((p - cen + vec2(wdt, 5.0 * dp) * 0.5) / dp);
    if (q.x < 0.0 || q.y < 0.0 || q.y > 4.0 || q.x > float(nd) * 4.0 - 1.5)
    {
        return 0.0;
    }
    int qx = int(q.x);
    int di = qx / 4;
    int cxd = qx - di * 4;
    if (cxd == 3)
    {
        return 0.0;
    }
    int v = value;
    for (int i = 0; i < 6; i++)
    {
        if (i < nd - 1 - di)
        {
            v /= 10;
        }
    }
    return float((FONT[v % 10] >> (int(q.y) * 3 + cxd)) & 1);
}

// Side panel: dark box with a light border and a coloured header strip. Returns the colour, sets inside.
vec3 panel(vec2 gp, vec4 b, float cs, vec3 hc, vec3 col, out bool inside)
{
    inside = gp.x >= b.x && gp.x <= b.z && gp.y >= b.y && gp.y <= b.w;
    if (!inside)
    {
        return col;
    }
    float e = 2.0 / cs;
    float brd = max(max(step(gp.x, b.x + e), step(b.z - e, gp.x)), max(step(gp.y, b.y + e), step(b.w - e, gp.y)));
    vec3 c = vec3(0.04, 0.04, 0.08);
    c = mix(c, hc * 0.8, step(b.w - 0.45, gp.y));
    return mix(c, vec3(0.62, 0.64, 0.72), brd);
}

vec4 render(vec2 uv)
{
    bool fsm = fullscr > 0.5;
    vec2 pix = uv * u_res;
    float nst = fsm ? floor(zoom + 0.5) : 1.0;
    float cols = 10.0 * nst;
    float cs = fsm ? u_res.x / cols : max(floor(u_res.y / 22.5), 2.0);
    vec2 org = fsm ? vec2(0.0) : floor((u_res - vec2(10.0, 20.0) * cs) * 0.5);
    float rvis = fsm ? floor(u_res.y / cs) : 20.0;
    // Game rows (fullscreen spawns two rows above the top edge) and number of finished bands kept below.
    int rg = int(rvis) + (fsm ? 2 : 0);
    int kb = fsm ? int(clamp(floor(min(float(rg) - 10.0, rvis * 0.55) / 4.0), 0.0, 12.0)) : 2;

    // Ticks: time-driven, or locked to beat subdivisions (1, 2, 4 or 8 per beat).
    float tk;
    if (beatsync > 0.5)
    {
        tk = u_beat * max(exp2(floor(log2(max(speed, 0.25) * 2.0) + 0.5)), 1.0);
    }
    else
    {
        tk = u_time * 8.0 * speed;
    }
    float tki = floor(tk);
    float ft = tk - tki;
    float cyc = floor((tki + 0.5) / 88.0);
    int tc = int(tki - cyc * 88.0);

    vec2 gp = (pix - org) / cs;
    vec2 gc = floor(gp);
    vec2 fr = gp - gc;
    float e1 = 1.0 / cs;

    // Per well strip: mirror (open column left or right) and a small time offset; per band: tiling and mirror.
    float sidx = fsm ? clamp(floor((gc.x + 0.5) / 10.0), 0.0, nst - 1.0) : 0.0;
    vec4 ns = rn4(vec2(sidx * 13.0 + 5.0, 201.0));
    bool ms = ns.r > 0.5;
    int o = fsm ? int(ns.g * 2.999) : 0;
    vec4 nb = rn4(vec2(mod(cyc, 256.0), 17.0 + sidx));
    int tidc = int(nb.r * 5.999);
    bool mbc = nb.g > 0.5;

    vec3 col = vec3(0.0);
    bool inwell = gc.x >= 0.0 && gc.x < cols && gc.y >= 0.0 && (fsm || gc.y < 20.0);
    if (inwell)
    {
        int cx = int(gc.x - sidx * 10.0);
        int cy = int(gc.y);
        int sx = ms ? 9 - cx : cx;

        // Settled cells: the bar in the open column after it locks, finished bands, and the band being built.
        int kind = 0;
        int ty = 0;
        bool mir = false;
        float tfade = 0.0;
        if (sx == 9)
        {
            if (cy < 4 && tc >= 78)
            {
                kind = 1;
            }
        }
        else
        {
            int j = cy / 4;
            if (j <= kb)
            {
                int tid = tidc;
                bool mb = mbc;
                if (j < kb)
                {
                    vec4 nl = rn4(vec2(mod(cyc - float(kb - j), 256.0), 17.0 + sidx));
                    tid = int(nl.r * 5.999);
                    mb = nl.g > 0.5;
                }
                int p = ownerat(tid, mb ? 8 - sx : sx, cy - 4 * j);
                if (j < kb || tc >= p * 8 + o + 6)
                {
                    kind = 1;
                    ty = TPC[tid * 9 + p] & 7;
                    mir = ms != mb;
                }
            }
        }

        // The piece in play: spawns at the top, turns and slides one step per tick while falling a row every
        // two ticks, hard-drops at tick 6 (a trail is drawn during that tick). Piece 9 is the bar.
        int kp = -1;
        int tau = 0;
        if (tc >= 72)
        {
            kp = 9;
            tau = tc - 72;
        }
        else if (tc >= o)
        {
            kp = (tc - o) / 8;
            tau = tc - o - kp * 8;
        }
        if (kp >= 0 && tau <= 6 && kind == 0)
        {
            int t = 0;
            int rf = 1;
            int bxf = 7;
            int byf = 0;
            int qx = sx;
            bool pm = false;
            if (kp < 9)
            {
                int code = TPC[tidc * 9 + kp];
                t = code & 7;
                rf = (code >> 3) & 3;
                bxf = ((code >> 5) & 15) - 4;
                byf = ((code >> 9) & 15) - 4 + 4 * kb;
                qx = mbc ? 8 - sx : sx;
                pm = ms != mbc;
            }
            int n = boxn(t);
            if (tau < 6)
            {
                int stp = rf == 3 ? -1 : rf;
                int rd = stp >= 0 ? min(tau, stp) : (tau >= 1 ? 3 : 0);
                int dx = bxf - (t == 1 ? 4 : 3);
                int adx = abs(dx);
                int rem = tau == 0 ? adx : max(adx - max(adx - 5, 0) - tau, 0);
                int bx = bxf - sign(dx) * rem;
                int by = rg - n - tau / 2;
                if (inpiece(t, rd, ivec2(qx - bx, cy - by)))
                {
                    kind = 2;
                }
                else if (rd == rf && bx == bxf && inpiece(t, rf, ivec2(qx - bxf, cy - byf)))
                {
                    kind = 3;
                }
            }
            else
            {
                int top = -1;
                for (int i = 0; i < 4; i++)
                {
                    if (inpiece(t, rf, ivec2(qx - bxf, i)))
                    {
                        top = i;
                    }
                }
                int ylo = byf + top;
                int yhi = rg - n - 2 + top;
                if (top >= 0 && cy > ylo && cy <= yhi)
                {
                    kind = 4;
                    tfade = float(cy - ylo) / max(float(yhi - ylo), 1.0);
                }
            }
            if (kind >= 2)
            {
                ty = t;
                mir = pm;
            }
        }

        // Line clear: the bottom four rows blink, then vanish from the centre outwards.
        float wht = 0.0;
        float bgf = 0.0;
        if (tc >= 78)
        {
            float pr = (float(tc - 78) + ft) / 10.0;
            bgf = flashs * 0.12 * max(0.0, 1.0 - pr * 4.0);
            if (kind == 1 && cy < 4)
            {
                if (pr < 0.5)
                {
                    wht = flashs * step(0.5, fract(tk));
                }
                else
                {
                    float w = (pr - 0.5) * 2.0;
                    float dc = abs(gc.x + 0.5 - cols * 0.5) / (cols * 0.5);
                    if (dc < w)
                    {
                        kind = 0;
                    }
                    else if (dc < w + 0.1)
                    {
                        wht = flashs;
                    }
                }
            }
        }

        vec3 bgc = vec3(0.03, 0.03, 0.07) + 0.025 * max(step(fr.x, e1), step(fr.y, e1)) + bgf;
        col = bgc;
        if (kind == 1 || kind == 2)
        {
            col = shade(blockcol(ty, mir), fr, cs);
        }
        else if (kind == 3)
        {
            vec3 gcol = blockcol(ty, mir);
            col = bgc + gcol * ghost * (0.08 + 0.6 * rimof(fr, max(floor(cs * 0.12), 1.0) / cs));
        }
        else if (kind == 4)
        {
            vec3 gcol = blockcol(ty, mir);
            float lane = 0.35 + 0.65 * step(abs(fr.x - 0.5), 0.28);
            col = bgc + gcol * ghost * (1.0 - ft) * (0.2 + 0.7 * (1.0 - tfade)) * lane;
        }
        col = mix(col, vec3(1.0), wht);
    }
    else if (!fsm)
    {
        // Backdrop: slow dim checker of 2x2 cells.
        vec2 bq = floor(gp * 0.5 + vec2(0.0, tk * 0.02));
        col = vec3(0.045, 0.035, 0.08) + 0.02 * mod(bq.x + bq.y, 2.0);
        if (gc.x >= -1.0 && gc.x <= 10.0 && gc.y >= -1.0 && gc.y <= 20.0)
        {
            col = shade(hsv2rgb(vec3(fract(0.62 + palet), 0.15, 0.55)), fr, cs);
        }
        else
        {
            int ic = int(cyc);
            int nlines = 4 * ic;
            int nlock = (tc < o + 6 ? 0 : min((tc - o - 6) / 8 + 1, 9)) + (tc >= 78 ? 1 : 0);
            float dp = max(floor(cs / 4.0), 1.0);
            bool inb = false;

            // Next piece.
            col = panel(gp, vec4(11.5, 13.5, 18.5, 19.5), cs, blockcol(2, false), col, inb);
            if (inb)
            {
                int cur = tc >= 72 ? 9 : (tc < o ? 0 : (tc - o) / 8);
                int nt = 0;
                bool nm = false;
                if (cur < 8)
                {
                    nt = TPC[tidc * 9 + cur + 1] & 7;
                    nm = ms != mbc;
                }
                else if (cur == 9)
                {
                    vec4 nn = rn4(vec2(mod(cyc + 1.0, 256.0), 17.0));
                    nt = TPC[int(nn.r * 5.999) * 9] & 7;
                    nm = ms != (nn.g > 0.5);
                }
                int n = boxn(nt);
                vec2 off = nt == 0 ? vec2(2.0, 2.5) : (nt == 1 ? vec2(1.0) : vec2(1.5, 2.0));
                vec2 pp = (pix - org) / cs - vec2(15.0, 16.2) + off;
                ivec2 pc = ivec2(floor(pp));
                if (nm)
                {
                    pc.x = n - 1 - pc.x;
                }
                if (inpiece(nt, 0, pc))
                {
                    col = shade(blockcol(nt, nm), fract(pp), cs);
                }
            }

            // Score.
            col = panel(gp, vec4(11.5, 8.5, 18.5, 12.0), cs, blockcol(1, false), col, inb);
            if (inb)
            {
                int score = (nlines * 100 + (ic * 10 + nlock) * 10) % 1000000;
                col = mix(col, vec3(0.95, 0.95, 1.0), digits(pix, floor(org + vec2(15.0, 10.0) * cs), score, 6, dp));
            }

            // Cleared lines.
            col = panel(gp, vec4(-8.5, 15.0, -1.5, 18.5), cs, blockcol(0, false), col, inb);
            if (inb)
            {
                col = mix(col, vec3(0.95, 0.95, 1.0), digits(pix, floor(org + vec2(-5.0, 16.5) * cs), nlines % 1000, 3, dp));
            }

            // Level, big digits.
            col = panel(gp, vec4(-8.5, 8.5, -1.5, 13.5), cs, blockcol(4, false), col, inb);
            if (inb)
            {
                int lvl = (1 + nlines / 10) % 100;
                col = mix(col, vec3(1.0, 0.9, 0.5), digits(pix, floor(org + vec2(-5.0, 10.8) * cs), lvl, 2, dp * 2.0));
            }
        }
    }
    return vec4(clamp(col, 0.0, 1.0), 1.0);
}
