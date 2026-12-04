// @name Retro: bricks
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 3 1 Speed
// @param bcols 4 14 10 Brick columns
// @param brows 2 8 5 Brick rows
// @param hue 0 1 0.55 Color
// @param rlen 6 60 24 Lap length
// @param pixsz 1 4 1 Pixel size
// @param pulse 0 1 0.5 Hit
// Self-playing brick breaker: a wall of coloured bricks that vanish (with a flash) at noise-chosen times, a bouncing ball with a short trail, a lagging paddle and a block score bar.
// One noise read per pixel (only inside the brick area), no trig, a handful of tri-wave evaluations; quarter size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Triangle wave 0..1..0 with period 1.
float tri(float a)
{
    return abs(2.0 * fract(a) - 1.0);
}

// Lower-left pixel of the ball at game time t; lo and hi bound that corner. Two incommensurate triangle waves.
vec2 ballpos(float t, vec2 lo, vec2 hi)
{
    vec2 k = vec2(tri(t * 0.173 + 0.31), tri(t * 0.247 + 0.07));
    return floor(lo + (hi - lo) * k);
}

// 1.0 when pixel q lies inside the box of size s whose lower-left pixel is o.
float inbox(vec2 q, vec2 o, vec2 s)
{
    vec2 d = q - o;
    return step(0.0, d.x) * step(d.x, s.x - 1.0) * step(0.0, d.y) * step(d.y, s.y - 1.0);
}

vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / pixsz);
    vec2 q = floor(uv * vres);
    float vw = vres.x;
    float vh = vres.y;
    float tg = u_time * speed;
    float bt = 1.0 - fract(u_beat);
    float pl = pulse * bt;
    float rd = floor(tg / rlen);
    float tr = tg - rd * rlen;

    // Layout in virtual pixels.
    float wt = max(floor(vw * 0.012), 1.0);
    float sb = max(floor(vh * 0.07), 4.0);
    float ptop = vh - sb;
    float m = wt + max(floor(vw * 0.03), 1.0);
    float bs = max(floor(vh * 0.035), 2.0);
    float py0 = max(floor(vh * 0.06), 2.0);
    float ph = max(floor(vh * 0.03), 2.0);
    float pw = max(floor(vw * 0.15), 6.0);
    float cw = max(floor(vw * 0.022), 3.0);

    // Score bar: 24 blocks fill up during the round, three lives on the right.
    if (q.y >= ptop)
    {
        vec3 sc = vec3(0.03, 0.03, 0.07);
        float sy = q.y - ptop;
        if (sy > 0.5 && sy < sb - 1.5)
        {
            float ix = floor((q.x - m) / cw);
            float lxb = q.x - m - ix * cw;
            if (ix > -0.5 && ix < 23.5 && lxb < cw - 1.0)
            {
                float nlit = floor(tr / rlen * 24.0);
                float lit = step(ix + 0.5, nlit);
                sc = mix(vec3(0.07, 0.07, 0.13), hsv2rgb(vec3(fract(hue + ix * 0.012), 0.7, 1.0)), lit);
            }
            float lx0 = vw - m - 3.0 * cw;
            float lv = floor((q.x - lx0) / cw);
            float lxl = q.x - lx0 - lv * cw;
            if (lv > -0.5 && lv < 2.5 && lxl < cw - 1.0)
            {
                sc = hsv2rgb(vec3(fract(hue + 0.5), 0.6, 1.0));
            }
        }
        return vec4(sc * (1.0 + 0.3 * pl), 1.0);
    }

    // Walls (left, right and the line under the score bar).
    if (q.x < wt || q.x >= vw - wt || q.y >= ptop - wt)
    {
        return vec4(hsv2rgb(vec3(fract(hue + 0.08), 0.5, 0.55 + 0.35 * pl)), 1.0);
    }

    // Background: dark gradient with a faint dot grid.
    vec3 col = vec3(0.02, 0.03, 0.08) + vec3(0.0, 0.02, 0.05) * (q.y / vh);
    if (mod(q.x, 8.0) < 0.5 && mod(q.y, 8.0) < 0.5)
    {
        col += vec3(0.05);
    }

    // Brick wall: each brick vanishes at its own noise-chosen second of the round, flashing just before.
    float nc = floor(bcols + 0.5);
    float nr = floor(brows + 0.5);
    float bw = (vw - 2.0 * m) / nc;
    float bh = max(floor(vh * 0.045), 3.0);
    float ytop = ptop - wt - max(floor(vh * 0.04), 2.0);
    float rx = q.x - m;
    float ry = ytop - 1.0 - q.y;
    if (rx >= 0.0 && rx < bw * nc && ry >= 0.0 && ry < bh * nr)
    {
        float cx = floor(rx / bw);
        float ri = floor(ry / bh);
        float lx = rx - cx * bw;
        float ly = ry - ri * bh;
        if (lx < bw - 1.0 && ly < bh - 1.0)
        {
            vec4 nz = noise((vec2(cx, ri) + 0.5 + rd * vec2(5.0, 11.0)) / 256.0);
            float te = floor(rlen * (0.12 + 0.8 * nz.r));
            if (tr < te)
            {
                float fl = step(te - tr, 0.45);
                float lite = step(ly, 0.5);
                float dark = step(bh - 2.5, ly);
                vec3 bc = hsv2rgb(vec3(fract(hue + ri / nr * 0.4 + nz.g * 0.04), 0.75, 0.9));
                bc *= 1.0 + 0.3 * lite - 0.3 * dark + 0.35 * pl;
                col = mix(bc, vec3(1.0), fl * 0.85);
            }
        }
    }

    // Ball (closed-form bounce), its trail and the lagging paddle.
    vec2 lo = vec2(wt, py0 + ph);
    vec2 hi = vec2(vw - wt - bs, ptop - wt - bs);
    vec2 bsz = vec2(bs);
    vec3 tc = hsv2rgb(vec3(fract(hue + 0.12), 0.5, 1.0));
    col = mix(col, tc, 0.18 * inbox(q, ballpos(tg - 0.18, lo, hi), bsz));
    col = mix(col, tc, 0.32 * inbox(q, ballpos(tg - 0.12, lo, hi), bsz));
    col = mix(col, tc, 0.5 * inbox(q, ballpos(tg - 0.06, lo, hi), bsz));
    col = mix(col, vec3(1.0), inbox(q, ballpos(tg, lo, hi), bsz));

    float px = clamp(floor(ballpos(tg - 0.35, lo, hi).x + bs * 0.5 - pw * 0.5), wt, vw - wt - pw);
    float inpd = inbox(q, vec2(px, py0), vec2(pw, ph));
    vec3 pc = hsv2rgb(vec3(fract(hue + 0.5), 0.35, 0.95)) * (1.0 + 0.25 * step(py0 + ph - 1.5, q.y));
    col = mix(col, pc, inpd);

    return vec4(col, 1.0);
}
