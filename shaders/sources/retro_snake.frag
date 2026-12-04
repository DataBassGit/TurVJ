// @name Retro: snake
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 3 1 Speed
// @param beatsync 0 1 0 Step per hit
// @param cellsz 4 10 5 Square size
// @param palet 0 1 0 Palette
// @param slen 3 30 6 Start length
// @param foods 3 16 8 Food per life
// @param snake2 0 1 0 Second snake
// @param pulse 0 1 0.5 Hit
// Grid snake game playing itself inside a ring of wall blocks: square segments with alternating shade, a head with eyes, the next food waiting ahead on the path, growth by one per food, a blinking death with a flash after the last food and a short restart; score digits on top. Optionally a second snake in the upper half.
// Stateless: each life walks a Hamiltonian path of the grid (strips of 1-4 rows walked in vertical zigzags, mirrored per life); a cell's path index and the cell at a path index are both closed-form, so a pixel compares its own index with the head index floor(steps).
// Per pixel: three noise reads, two trig calls (palette), four closed-form path evaluations, no loops; quarter size (240x135).

// 3x5 digits, 7-segment style. Bit (row * 3 + 2 - col), row 0 = bottom, col 0 = left.
const int FONT[10] = int[10](31599, 4681, 29671, 29647, 23497, 31183, 31215, 29257, 31727, 31695);

// Rotate a colour around the grey axis; cs = (cos, sin) of the angle.
vec3 hrot(vec3 c, vec2 cs)
{
    vec3 k = vec3(0.57735);
    return c * cs.x + cross(k, c) * cs.y + k * dot(k, c) * (1.0 - cs.x);
}

// 1.0 for an odd whole number (also negative), 0.0 for an even one.
float odd(float v)
{
    return step(1.0, mod(v + 0.5, 2.0));
}

// Path index of play cell c (0..w-1, 0..ny-1). The grid is cut into horizontal strips of s rows (the last may be lower);
// strips are walked alternately to the right and to the left, each column of a strip alternately up and down.
// w is odd, so every strip ends in its top row right below the start of the next one. m flips x and/or y (0 or 1).
float pathidx(vec2 c, float s, vec2 m, float w, float ny)
{
    float x = mix(c.x, w - 1.0 - c.x, m.x);
    float y = mix(c.y, ny - 1.0 - c.y, m.y);
    float k = floor((y + 0.5) / s);
    float y0 = k * s;
    float sh = min(s, ny - y0);
    float ly = y - y0;
    float lx = mix(x, w - 1.0 - x, odd(k));
    float ry = mix(ly, sh - 1.0 - ly, odd(lx));
    return w * y0 + lx * sh + ry;
}

// Inverse of pathidx: the play cell at path index i.
vec2 pathcell(float i, float s, vec2 m, float w, float ny)
{
    float k = floor((i + 0.5) / (w * s));
    float y0 = k * s;
    float sh = max(min(s, ny - y0), 1.0);
    float r = i - w * y0;
    float lx = floor((r + 0.5) / sh);
    float rr = r - lx * sh;
    float ly = mix(rr, sh - 1.0 - rr, odd(lx));
    float x = mix(lx, w - 1.0 - lx, odd(k));
    float y = y0 + ly;
    return vec2(mix(x, w - 1.0 - x, m.x), mix(y, ny - 1.0 - y, m.y));
}

// Food k of life lf sits jit() steps after step k * G of the walk; jit < G / 2 + 1, so k = floor(step / G) finds it.
float jit(float k, float lf, float sid, float G)
{
    vec4 n = noise((vec2(mod(k * 7.0 + lf * 13.0, 256.0), 90.0 + sid * 9.0) + 0.5) / 256.0);
    return floor(n.r * floor(G * 0.5));
}

// 1.0 when local pixel l (from the lower-left corner of the number) is lit in the three-digit number val; leading zeros hidden.
float numpx(vec2 l, float val, float ds)
{
    if (l.x < 0.0 || l.y < 0.0 || l.x >= 11.0 * ds || l.y >= 5.0 * ds)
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
    int sl = int(slot + 0.5);
    int pw = sl == 0 ? 100 : (sl == 1 ? 10 : 1);
    if (sl < 2 && iv < pw)
    {
        return 0.0;
    }
    int dg = (iv / pw) % 10;
    int bit = int(row + 0.5) * 3 + (2 - int(cx + 0.5));
    return float((FONT[dg] >> bit) & 1);
}

vec4 render(vec2 uv)
{
    vec2 p = floor(uv * u_res);
    float W = u_res.x;
    float H = u_res.y;
    float bt = 1.0 - fract(u_beat);
    float pl = pulse * bt * bt;

    // Layout: score bar on top; below it a ring of wall cells around w x ny play cells of cs pixels, w odd.
    // With the second snake a wall row splits the play cells: snake 0 below (rows 0..nyb-1), snake 1 above.
    float cs = floor(cellsz + 0.5);
    float ds = max(floor(H / 60.0), 1.0);
    float hf = H - 7.0 * ds;
    float w = floor(W / cs) - 2.0;
    w -= 1.0 - odd(w);
    float rows = floor(hf / cs);
    float ny = rows - 2.0;
    vec2 org = floor((vec2(W, hf) - vec2(w + 2.0, rows) * cs) * 0.5);
    bool two = snake2 > 0.5;
    float nyb = two ? floor((ny - 1.0) * 0.5) : ny;

    vec2 g = floor((p - org + 0.5) / cs) - 1.0;
    vec2 lp = p - org - (g + 1.0) * cs;
    bool inbar = p.y > hf - 0.5;
    bool rside = two && (inbar ? p.x >= W * 0.5 : g.y > nyb + 0.5);
    float sid = rside ? 1.0 : 0.0;
    float nyl = rside ? ny - nyb - 1.0 : nyb;
    vec2 gl = vec2(g.x, g.y - sid * (nyb + 1.0));

    // Life of this pixel's snake: MV moving steps (NFe foods G steps apart, then a few more), DS steps dead.
    float N = w * nyl;
    float L0 = floor(slen + 0.5);
    float NF = floor(foods + 0.5);
    float G = clamp(floor((N - L0 - 4.0) / (NF + 1.0)), 4.0, 28.0);
    float NFe = clamp(floor((N - L0 - 4.0) / G) - 1.0, 1.0, NF);
    float MV = NFe * G + floor(G * 0.5) + 2.0;
    float LL = MV + 14.0;
    float spb = max(floor(speed * 4.0 + 0.5), 1.0);
    float stc = (beatsync > 0.5 ? u_beat * spb : u_time * speed * 8.0) + sid * 53.0;
    float lf = floor(stc / LL);
    float lsc = stc - lf * LL;
    float hr = min(floor(lsc), MV);
    float dead = step(MV + 1.0, lsc);
    float flash = dead * (1.0 - clamp((lsc - MV - 1.0) / 5.0, 0.0, 1.0));

    // Per life: strip height, mirroring and where on the path the tail starts.
    vec4 nl = noise((vec2(mod(lf * 3.0 + sid * 101.0, 256.0), 31.0) + 0.5) / 256.0);
    float s = 1.0 + floor(nl.r * 3.99);
    vec2 mr = step(0.5, nl.gb);
    float s0 = floor(nl.a * max(N - L0 - MV + 0.99, 1.0));
    float base = s0 + L0 - 1.0;
    float h = base + hr;

    // Foods eaten so far (one per G steps, jittered), snake length.
    float kh = floor((hr + 0.5) / G);
    float eaten = clamp(kh - 1.0 + step(kh * G + jit(kh, lf, sid, G), hr), 0.0, NFe);
    float len = L0 + eaten;

    // This cell: its path index, body distance from the head, and whether the next food lies here.
    float ci = pathidx(gl, s, mr, w, nyl);
    float d = h - ci;
    float rel = ci - base;
    float kc = floor((rel + 0.5) / G);
    float jc = jit(kc, lf, sid, G);
    bool food = abs(kc - eaten - 1.0) < 0.5 && kc < NFe + 0.5 && abs(rel - kc * G - jc) < 0.5 && dead < 0.5;

    // Gap pixels between two cells: filled when both neighbours are consecutive body segments.
    bool gapx = lp.x > cs - 1.5;
    bool gapy = lp.y > cs - 1.5;
    vec2 nbo = gapx ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
    bool nbok = gapx ? gl.x < w - 1.5 : gl.y < nyl - 1.5;
    float dn = h - pathidx(gl + nbo, s, mr, w, nyl);

    // Heading of the head: from the cell before it.
    vec2 hd = clamp(pathcell(h, s, mr, w, nyl) - pathcell(h - 1.0, s, mr, w, nyl), -1.0, 1.0);

    vec3 sc = rside ? vec3(1.0, 0.55, 0.15) : vec3(0.3, 0.95, 0.35);
    vec3 col = vec3(0.01, 0.012, 0.03);
    if (inbar)
    {
        // Score bar: points of the snake on this side; with one snake the right number counts lives.
        col = p.y < hf + 0.5 ? vec3(0.25, 0.27, 0.45) : vec3(0.02, 0.02, 0.06);
        bool lft = p.x < W * 0.5;
        bool pts = two || lft;
        vec2 dorg = lft ? vec2(org.x + cs, hf + ds) : vec2(W - org.x - cs - 11.0 * ds, hf + ds);
        float on = numpx(p - dorg, pts ? eaten * 10.0 : mod(lf, 999.0) + 1.0, ds);
        col = mix(col, (pts ? sc : vec3(0.8, 0.8, 0.95)) * (1.0 + 0.3 * pl), on);
    }
    else if (g.x > -1.5 && g.x < w + 0.5 && g.y > -1.5 && g.y < ny + 0.5)
    {
        bool wall = g.x < -0.5 || g.x > w - 0.5 || g.y < -0.5 || g.y > ny - 0.5 || (two && abs(g.y - nyb) < 0.5);
        if (wall)
        {
            // Wall block with a bevel.
            float lite = max(step(cs - 1.5, lp.y), step(lp.x, 0.5));
            float shad = max(step(lp.y, 0.5), step(cs - 1.5, lp.x)) * (1.0 - lite);
            col = vec3(0.32, 0.36, 0.62) * (1.0 + 0.45 * lite - 0.5 * shad) * (1.0 + 0.4 * pl);
        }
        else
        {
            // Floor: faint checker with a dot in every cell corner.
            col = vec3(0.03, 0.05, 0.06) + 0.012 * odd(g.x + g.y);
            if (lp.x < 0.5 && lp.y < 0.5)
            {
                col += vec3(0.04);
            }
            bool inner = !gapx && !gapy;
            float c = (cs - 2.0) * 0.5;

            // Food: a round blob with a stem, swelling on the beat.
            if (food && inner)
            {
                vec2 u = abs(lp - c);
                if (u.x + u.y < c + 0.6 + 0.6 * pl)
                {
                    col = vec3(1.0, 0.2, 0.25) * (1.0 + 0.4 * pl);
                }
                if (lp.y > cs - 2.5 && abs(lp.x - c) < 0.6)
                {
                    col = vec3(0.3, 0.9, 0.2);
                }
            }

            // Snake: body squares, joints in the gaps, head with eyes; blinking pale when dead.
            float inb = step(-0.5, d) * step(d, len - 0.5);
            float inn = step(-0.5, dn) * step(dn, len - 0.5);
            bool joint = (gapx != gapy) && nbok && inb * inn > 0.5 && abs(d - dn) < 1.5;
            float vis = 1.0 - dead * step(0.5, fract(u_time * 5.0));
            if (vis > 0.5 && ((inner && inb > 0.5) || joint))
            {
                float dd = joint ? max(d, dn) : d;
                float shade = (1.0 - 0.4 * clamp(dd / len, 0.0, 1.0)) * (1.0 - 0.22 * odd(dd));
                col = mix(sc * shade, vec3(0.9), 0.6 * dead);
                if (inner && d < 0.5)
                {
                    col = mix(sc, vec3(1.0), 0.35 + 0.3 * dead) * (1.0 + 0.3 * pl);
                    vec2 u = lp - c;
                    float al = dot(u, hd);
                    float sd = abs(dot(u, vec2(-hd.y, hd.x)));
                    float big = step(6.5, cs);
                    if (abs(al - (c - 1.0)) < 0.6 + 0.5 * big && sd > c - 0.6 - big)
                    {
                        col = vec3(0.02, 0.02, 0.05);
                    }
                }
            }
        }
    }

    // Death flash over this snake's half (and its score).
    col = mix(col, vec3(1.0), flash * 0.6);

    // Palette: rotate the hue, then squeeze every channel to 16 levels.
    float ha = palet * 6.2831853;
    col = hrot(clamp(col, 0.0, 1.0), vec2(cos(ha), sin(ha)));
    col = floor(clamp(col, 0.0, 1.0) * 15.0 + 0.5) / 15.0;
    return vec4(col, 1.0);
}
