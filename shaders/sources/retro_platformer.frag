// @name Retro: platformer
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 4 1 Speed
// @param pixsz 2 12 3 Pixel size
// @param hue 0 1 0 Palette
// @param tod 0 1 0.5 Time of day
// @param blkd 0 1 0.6 Block density
// @param pulse 0 1 0.5 Hit per beat
// @param actors 0 1 1 Characters
// Side-scrolling platform world: sky, parallax clouds and hills, brick ground with gaps, floating blocks, a helmeted kid with a scarf who runs and jumps every gap and critter, beetle critters pacing the ground, spinning gems above blocks.
// Six noise reads and two trig calls per pixel, no loops; sprites are 2-bit masks in const int arrays; quarter size, every pixel quantised to a big block.
vec4 rn4(vec2 tile)
{
    return noise((tile + 0.5) / 256.0);
}

// Hero, 12x16, 2 bits per pixel (x = 0 in the lowest bits), row 0 = top. Rows 0-9 shared,
// then rows 10-15 for frames 0-2 (run) and 3 (jump). 1 suit or scarf, 2 helmet, 3 visor and boots.
const int HERO[34] = int[34](
    43520, 699040, 2796200, 4193960, 3927720, 4193960, 699040, 349509, 349508, 1398080,
    2446688, 349504, 328000, 1310800, 5242900, 15728655,
    2446656, 349504, 87296, 332800, 988160, 15360,
    349536, 349504, 83200, 328000, 4128848, 60,
    9786704, 349504, 349520, 327700, 1376316, 983040);

// Beetle critter, 8x8, facing left, two walk frames of 8 rows. 1 shell, 2 eye, 3 pupil and legs.
const int CRIT[16] = int[16](
    49200, 13760, 21840, 21924, 21988, 21845, 52428, 771,
    12480, 13760, 21840, 21924, 21988, 21845, 13107, 12336);

// Gap of ground chunk gc (14 tiles) from its noise r: world x of the first gap pixel and one past
// the last; both equal when the chunk has no gap. Same formula as the ground drawing below.
vec2 gapof(vec4 r, float gc)
{
    float gst = 3.0 + floor(r.g * 6.0);
    float gwd = (2.0 + floor(r.b * 3.0)) * step(0.55, r.r);
    float x0 = (gc * 14.0 + gst) * 8.0;
    return vec2(x0, x0 + gwd * 8.0);
}

// Critter of chunk gc: x = world x of its left edge, y = 1 when facing right, z = walk frame, w = 1 when present.
// It paces the longer solid stretch of its own chunk (never over the gap, never within 6 px of the chunk ends),
// starting to walk left once it comes on screen, turning at the ends.
vec4 critof(vec4 r, float gc, float sc, float vw)
{
    float cb = gc * 112.0;
    vec2 g = gapof(r, gc);
    float a0 = cb + 8.0;
    float a1 = cb + 97.0;
    if (g.y > g.x + 0.5)
    {
        float lp = g.x - 17.0 - cb;
        float lq = cb + 95.0 - g.y;
        if (lp > lq)
        {
            a1 = g.x - 9.0;
        }
        else
        {
            a0 = g.y + 2.0;
        }
    }
    float len = a1 - a0;
    float d = max(sc + vw - a1, 0.0) * 0.35 + fract(r.a * 7.0) * len;
    float m = mod(d, 2.0 * len);
    float ex = floor(a1 - (len - abs(len - m)));
    return vec4(ex, step(len, m), mod(floor(d / 3.0), 2.0), step(r.a, 0.6));
}

vec3 hrot(vec3 c, vec2 cs)
{
    vec3 k = vec3(0.57735);
    return c * cs.x + cross(k, c) * cs.y + k * dot(k, c) * (1.0 - cs.x);
}

vec3 brickc(vec2 l, vec3 b1, vec3 mort)
{
    float course = floor(l.y / 4.0);
    float jx = mod(l.x + 4.0 * course, 8.0);
    float ly4 = mod(l.y, 4.0);
    float mrt = max(step(ly4, 0.5), step(jx, 0.5));
    return mix(b1 * (1.0 + 0.18 * step(2.5, ly4)), mort, mrt);
}

vec3 hillc(vec3 base, float depth, vec2 vpx)
{
    float chk = mod(vpx.x + vpx.y, 2.0);
    float bnd = mod(floor(vpx.y / 3.0), 2.0);
    float edg = step(depth, 2.5);
    return base * (1.0 + 0.3 * edg) * (1.0 - 0.15 * chk * (1.0 - bnd) * (1.0 - edg));
}

vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / pixsz);
    vec2 vp = floor(uv * vres);
    float px = vp.x;
    float py = vp.y;
    float vh = vres.y;
    float sc = floor(u_time * speed * 36.0);
    float bt = 1.0 - fract(u_beat);
    float nd = clamp(tod * 2.0, 0.0, 1.0);
    float dsk = clamp(tod * 2.0 - 1.0, 0.0, 1.0);
    float dk = clamp(tod * 3.0, 0.0, 1.0);
    vec3 lc = vec3(mix(0.3, 1.0, dk)) * mix(vec3(1.0), vec3(1.15, 0.8, 0.65), dsk);

    // Sky: six dithered bands between a bottom and a top colour.
    vec3 top = mix(mix(vec3(0.03, 0.03, 0.18), vec3(0.15, 0.4, 0.95), nd), vec3(0.28, 0.12, 0.5), dsk);
    vec3 bot = mix(mix(vec3(0.15, 0.08, 0.35), vec3(0.62, 0.85, 1.0), nd), vec3(1.0, 0.55, 0.2), dsk);
    float band = floor(py / vh * 6.0 + mod(px + py, 2.0) * 0.3);
    vec3 col = mix(bot, top, clamp(band / 5.0, 0.0, 1.0));

    // Sun or moon, a round blob of big pixels.
    vec2 sd = vp - vec2(vres.x * 0.76, vh * (0.78 - 0.3 * dsk));
    float sr = max(vh * 0.07, 3.0);
    if (dot(sd, sd) < sr * sr)
    {
        col = mix(vec3(0.85, 0.9, 1.0), vec3(1.0, 0.9, 0.35), step(0.2, tod));
    }

    // Clouds: 32x16 pixel cells, each may hold two stacked blocks.
    float cxw = px + floor(sc * 0.1);
    vec2 ccell = vec2(floor(cxw / 32.0), floor(py / 16.0));
    vec4 cr = rn4(ccell);
    vec2 cl = vec2(cxw - ccell.x * 32.0, py - ccell.y * 16.0);
    float co = floor(cr.g * 6.0);
    float inA = step(2.0, cl.x) * step(cl.x, 29.0) * step(3.0, cl.y) * step(cl.y, 7.0);
    float inB = step(8.0 + co, cl.x) * step(cl.x, 19.0 + co) * step(8.0, cl.y) * step(cl.y, 11.0);
    float cm = max(inA, inB) * step(0.8, cr.r) * step(0.55 * vh, ccell.y * 16.0);
    vec3 cc = mix(vec3(0.3, 0.3, 0.5), vec3(1.0), dk) * mix(vec3(1.0), vec3(1.1, 0.85, 0.8), dsk);
    cc *= 1.0 - 0.18 * step(cl.y, 4.5);
    col = mix(col, cc, cm);

    // Far hills (slow) and middle hills (faster, striped).
    float fxw = px + floor(sc * 0.2);
    float h1 = floor(vh * (0.2 + 0.22 * noise(vec2(fxw / 26.0 + 0.5, 1.5) / 256.0).r));
    if (py < h1)
    {
        col = hillc(vec3(0.28, 0.5, 0.62), h1 - py, vp) * lc;
    }
    float mxw = px + floor(sc * 0.45);
    float h2 = floor(vh * (0.1 + 0.2 * noise(vec2(mxw / 14.0 + 0.5, 3.5) / 256.0).g));
    if (py < h2)
    {
        col = hillc(vec3(0.18, 0.6, 0.25), h2 - py, vp) * lc;
    }

    // Ground: two rows of 8x8 tiles, gaps decided per chunk of 14 tiles.
    float wx = px + sc;
    float gx = floor(wx / 8.0);
    float ty = floor(py / 8.0);
    vec2 l = vec2(wx - gx * 8.0, py - ty * 8.0);
    float gc = floor(gx / 14.0);
    vec4 gr = rn4(vec2(gc, 40.0));
    float gli = gx - gc * 14.0;
    float gst = 3.0 + floor(gr.g * 6.0);
    float gwd = 2.0 + floor(gr.b * 3.0);
    float gap = step(0.55, gr.r) * step(gst, gli) * step(gli, gst + gwd - 1.0);
    if (ty < 1.5 && gap < 0.5)
    {
        vec3 g = brickc(l, vec3(0.62, 0.38, 0.2), vec3(0.25, 0.14, 0.1));
        if (ty > 0.5)
        {
            if (l.y > 5.5)
            {
                g = vec3(0.35, 0.8, 0.25);
            }
            else if (l.y > 4.5)
            {
                g = vec3(0.15, 0.5, 0.15);
            }
        }
        col = g * lc;
    }

    // Floating blocks: per segment of 6 tiles a row of 2-4 blocks, bricks alternating with gold ones.
    float sidx = floor(gx / 6.0);
    vec4 sr4 = rn4(vec2(sidx, 41.0));
    float sl = gx - sidx * 6.0;
    float bs = 1.0 + floor(sr4.g * 2.0);
    float bw = 2.0 + floor(sr4.b * 3.0);
    float brow = 4.0 + floor(sr4.a * 3.0);
    float isb = step(sr4.r + 0.001, blkd * 0.85) * step(bs, sl) * step(sl, bs + bw - 1.0) * (1.0 - abs(sign(ty - brow)));
    if (isb > 0.5)
    {
        bool brd = l.x < 0.5 || l.x > 6.5 || l.y < 0.5 || l.y > 6.5;
        vec3 bc;
        if (mod(sl - bs, 2.0) > 0.5)
        {
            bc = vec3(1.0, 0.72, 0.1);
            bool riv = (l.x < 1.5 || l.x > 5.5) && (l.y < 1.5 || l.y > 5.5);
            bool gem = l.x > 2.5 && l.x < 4.5 && l.y > 2.5 && l.y < 4.5;
            if (riv)
            {
                bc = vec3(0.7, 0.45, 0.05);
            }
            if (gem)
            {
                bc = vec3(1.0, 0.95, 0.6);
            }
            bc = mix(bc, vec3(1.0), pulse * 0.6 * bt * bt);
            if (brd)
            {
                bc = vec3(0.4, 0.2, 0.05);
            }
        }
        else
        {
            bc = brickc(l, vec3(0.8, 0.4, 0.2), vec3(0.3, 0.14, 0.08));
        }
        col = bc * lc;
    }

    // Hero: fixed screen column, world x = column + scroll. Jump height is a parabola over the gap of
    // the hero's chunk (take-off 10 px before the gap, landing 10 px after) or over its critter.
    float act = step(0.5, actors);
    vec3 lca = mix(vec3(1.0), lc, 0.5);
    float hcx = floor(vres.x * 0.3);
    float hw = hcx + sc;
    float hc = floor(hw / 112.0);
    vec4 hr = rn4(vec2(hc, 40.0));
    vec2 hg = gapof(hr, hc);
    float gw = hg.y - hg.x;
    float dj = (hw - (hg.x + hg.y) * 0.5) / (gw * 0.5 + 10.0);
    float jh = (12.0 + gw * 0.25) * max(1.0 - dj * dj, 0.0) * step(0.5, gw);
    vec4 hcr = critof(hr, hc, sc, vres.x);
    float de = (hw - hcr.x - 4.0) / 14.0;
    jh = max(jh, 17.0 * max(1.0 - de * de, 0.0) * hcr.w);
    float fb = fract(u_beat);
    float hy = 16.0 + floor(jh + pulse * 20.0 * fb * (1.0 - fb));

    // Gems: above the brick blocks of some block rows, two-frame spin, gone once the hero has passed them.
    float csel = step(0.4, fract(sr4.g * 5.0 + sr4.a * 3.0));
    float gemx = gx * 8.0 + 4.0;
    float isg = step(sr4.r + 0.001, blkd * 0.85) * step(bs, sl) * step(sl, bs + bw - 1.0)
        * (1.0 - step(0.5, mod(sl - bs, 2.0))) * (1.0 - abs(sign(ty - brow - 1.0))) * csel * step(hw, gemx);
    if (act * isg > 0.5)
    {
        float sp = step(0.5, fract(u_time * 2.5 + gx * 0.37));
        vec2 dg = abs(l - 3.5);
        float gv = dg.x * (1.0 + 2.0 * sp) + dg.y;
        float gt = 3.0 + sp;
        if (gv < gt + 0.25)
        {
            vec3 gm = vec3(1.0, 0.3, 0.75);
            gm = mix(gm, vec3(0.55, 0.1, 0.45), step(gt - 0.5, gv));
            gm = mix(gm, vec3(1.0, 0.9, 1.0), step(gv, gt - 1.5));
            col = mix(gm, vec3(1.0), pulse * 0.5 * bt * bt) * lca;
        }
    }

    // Critter of this pixel's chunk, standing on the ground top (y 16..23).
    vec4 ec = critof(gr, gc, sc, vres.x);
    float esx = wx - ec.x;
    float ery = 23.0 - py;
    if (act * ec.w > 0.5 && esx > -0.5 && esx < 7.5 && ery > -0.5 && ery < 7.5)
    {
        float efx = ec.y > 0.5 ? 7.0 - esx : esx;
        int eidx = clamp(int(ec.z + 0.5) * 8 + int(ery + 0.5), 0, 15);
        int ecode = (CRIT[eidx] >> (2 * int(efx + 0.5))) & 3;
        if (ecode > 0)
        {
            vec3 ecl = ecode == 1 ? vec3(0.6, 0.2, 0.85) : (ecode == 2 ? vec3(1.0) : vec3(0.08, 0.04, 0.15));
            col = ecl * lca;
        }
    }

    // Hero sprite on top: 4-frame run cycle (0 1 2 1) from the scroll, frame 3 while jumping.
    float hsx = px - (hcx - 6.0);
    float hry = hy + 15.0 - py;
    if (act > 0.5 && hsx > -0.5 && hsx < 11.5 && hry > -0.5 && hry < 15.5)
    {
        float cyc = mod(floor(sc / 5.0), 4.0);
        float hf = jh > 1.0 ? 3.0 : (cyc > 2.5 ? 1.0 : cyc);
        int hrow = int(hry + 0.5);
        int hidx = hrow < 10 ? hrow : 10 + int(hf + 0.5) * 6 + (hrow - 10);
        hidx = clamp(hidx, 0, 33);
        int hxi = int(hsx + 0.5);
        int hcode = (HERO[hidx] >> (2 * hxi)) & 3;
        if (hcode > 0)
        {
            bool scarf = hrow == 7 || (hrow == 8 && hxi < 3);
            vec3 hcl = vec3(0.1, 0.06, 0.22);
            if (hcode == 1)
            {
                hcl = scarf ? vec3(1.0, 0.45, 0.1) : vec3(0.1, 0.72, 0.78);
            }
            else if (hcode == 2)
            {
                hcl = vec3(1.0, 0.92, 0.72);
            }
            col = hcl * lca;
        }
    }

    // Palette: rotate the hue, then squeeze every channel to 8 levels.
    float ha = hue * 6.2832;
    col = hrot(clamp(col, 0.0, 1.0), vec2(cos(ha), sin(ha)));
    col = floor(clamp(col, 0.0, 1.0) * 7.0 + 0.5) / 7.0;
    return vec4(col, 1.0);
}
