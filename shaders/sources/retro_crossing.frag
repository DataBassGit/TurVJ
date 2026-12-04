// @name Retro: road crossing
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 3 1 Speed
// @param beatsync 0 1 1 Jump to beat
// @param traffic 0 1 0.6 Traffic density
// @param palet 0 1 0 Palette
// @param zoom 0 1 1 Stripe height
// @param pulse 0 1 0.5 Hit
// Top-down crossing game playing itself: grass bank, five road lanes of cars and lorries, a paved strip, a river of drifting logs and lily pads, the goal bank; two spotted beetles hop up lane by lane, ride the logs and start again after a little flash at the top.
// Stateless: every lane is a scrolling row of cells (one noise texel per cell); a beetle's x in a road lane is the far end of a gap computed from the same cell grid, which stays free for the whole hop, on the river it sits on a log or pad.
// Per pixel: 4 noise reads (lane cell, ground texture, 2 beetle runs), 2 trig (final hue rotation), no loops over noise; quarter size (240x135).

// Lane table, row 0 = bottom bank. Kind: 0 start bank, 1 cars, 2 lorries, 3 logs, 4 lily pads, 5 paved strip, 6 goal bank.
const int LKIND[12] = int[12](0, 1, 2, 1, 2, 1, 5, 3, 4, 3, 4, 6);
const float LDIR[12] = float[12](0.0, 1.0, -1.0, 1.0, -1.0, 1.0, 0.0, -1.0, 1.0, -1.0, 1.0, 0.0);
// Speed in pixels per world second, cell width, minimal object length and length range.
// Road lanes keep cw - (LMIN + LRNG) >= 11 + LV / 2, so a gap holds a beetle for one hop unit (0.5 world s).
const float LV[12] = float[12](0.0, 14.0, 9.0, 20.0, 11.0, 24.0, 0.0, 8.0, 12.0, 10.0, 14.0, 0.0);
const float LCW[12] = float[12](40.0, 34.0, 44.0, 38.0, 48.0, 36.0, 40.0, 36.0, 34.0, 40.0, 38.0, 40.0);
const float LMIN[12] = float[12](0.0, 8.0, 15.0, 7.0, 16.0, 8.0, 0.0, 16.0, 16.0, 18.0, 16.0, 0.0);
const float LRNG[12] = float[12](0.0, 3.0, 5.0, 3.0, 6.0, 2.0, 0.0, 9.0, 1.0, 9.0, 1.0, 0.0);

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

// Rotate the hue of c by a turns (rotation around the grey axis).
vec3 huerot(vec3 c, float a)
{
    float an = a * 6.2831853;
    float cs = cos(an);
    float sn = sin(an);
    vec3 k = vec3(0.57735027);
    return c * cs + cross(k, c) * sn + k * dot(k, c) * (1.0 - cs);
}

// Lanes use a coordinate a = dir * x along the traffic; objects move towards +a and sit at the low end of each cell.
// Road: left screen column of a beetle that lands at world time tl near column xn, placed 2 px behind the next object,
// so the object it came after (moving away from it in the lane frame) never catches up during the hop unit.
float roadx(int j, float tl, float xn)
{
    float dir = LDIR[j];
    float v = LV[j];
    float cw = LCW[j];
    float an = dir * xn - 4.0;
    float a = floor((an - v * tl + 10.0) / cw + 0.5) * cw - 10.0 + v * tl;
    return floor(dir > 0.0 ? a : -a - 8.0);
}

// River: left screen column at time te of a beetle that boarded a log or the first pad of a chain at time tl near column xn.
float riverx(int j, float tl, float te, float xn)
{
    float dir = LDIR[j];
    float v = LV[j];
    float cw = LCW[j];
    float off = LKIND[j] == 3 ? 4.0 : 0.0;
    float an = dir * xn - 4.0;
    float c = floor((an - v * tl - off) / cw + 0.5);
    float a = c * cw + off + v * te;
    return floor(dir > 0.0 ? a : -a - 8.0);
}

// Beetle column in row j, landed at tl, seen at te; du = one hop unit in world seconds. No recursion: the strip and the
// goal bank reuse the row below them at the moment of the hop.
float critx(int jj, float tl, float te, float xn, float du)
{
    int j = jj < 0 ? 0 : (jj > 11 ? 11 : jj);
    int kd = LKIND[j];
    float x = floor(xn - 4.0);
    if (kd == 1 || kd == 2)
    {
        x = roadx(j, tl, xn);
    }
    else if (kd == 3 || kd == 4)
    {
        x = riverx(j, tl, te, xn);
    }
    else if (kd == 5)
    {
        x = roadx(5, tl - du, xn);
    }
    else if (kd == 6)
    {
        x = riverx(10, tl - du, tl, xn);
    }
    return x;
}

// Spotted beetle seen from above, 8x8, y = 0 is the top row, mirrored left/right.
// Codes: 0 none, 1 shell, 2 seam and spots, 3 head and antennae, 4 eye, 5 legs. fr swaps the leg pairs.
float bugspr(float x, float y, float fr)
{
    if (x < -0.5 || x > 7.5 || y < -0.5 || y > 7.5)
    {
        return 0.0;
    }
    float mx = x < 3.5 ? x : 7.0 - x;
    if (y < 0.5)
    {
        return abs(mx - 1.0) < 0.5 ? 3.0 : 0.0;
    }
    if (y < 1.5)
    {
        return mx > 1.5 ? (mx < 2.5 ? 4.0 : 3.0) : 0.0;
    }
    if (mx < 0.5)
    {
        bool leg = abs(y - 4.0) < 0.5;
        if (fr < 0.5)
        {
            leg = leg || abs(y - 3.0) < 0.5 || abs(y - 6.0) < 0.5;
        }
        else
        {
            leg = leg || abs(y - 2.0) < 0.5 || abs(y - 5.0) < 0.5;
        }
        return leg ? 5.0 : 0.0;
    }
    if (y < 2.5 || y > 6.5)
    {
        return mx > 1.5 ? (mx > 2.5 ? 2.0 : 1.0) : 0.0;
    }
    if (mx > 2.5)
    {
        return 2.0;
    }
    if ((abs(mx - 2.0) < 0.5 && abs(y - 4.0) < 0.5) || (abs(mx - 1.0) < 0.5 && abs(y - 6.0) < 0.5))
    {
        return 2.0;
    }
    return 1.0;
}

vec4 render(vec2 uv)
{
    vec2 vp = floor(uv * u_res);
    vec2 pc = vp + 0.5;
    float vw = u_res.x;
    float vh = u_res.y;
    float bt = 1.0 - fract(u_beat);
    float lum = 1.0 + pulse * 0.5 * bt * bt;

    // World clock: seconds, or half-beats when synced, so that one hop unit (0.5) is one beat at speed 1.
    float du = 0.5;
    float wt = speed * (beatsync > 0.5 ? u_beat * 0.5 : u_time);
    float hc = wt / du;

    // Rows.
    float lh = floor(mix(9.0, max(9.0, floor(vh / 12.0)), zoom));
    float oy = floor((vh - 12.0 * lh) * 0.5);
    float ry = vp.y - oy;
    float rowf = floor(ry / lh);
    float ly = ry - rowf * lh;
    int j = int(clamp(rowf, 0.0, 11.0));
    int kd = LKIND[j];
    float dir = LDIR[j];
    float v = LV[j];
    float cw = LCW[j];
    vec4 tex = noise(pc / 256.0);

    // Background of the row.
    vec3 col = vec3(0.0);
    if (kd == 0 || kd == 6)
    {
        col = tex.r > 0.55 ? vec3(0.24, 0.6, 0.22) : vec3(0.18, 0.5, 0.18);
        if (tex.g > (kd == 6 ? 0.93 : 0.97))
        {
            col = hsv2rgb(vec3(tex.b, 0.55, 1.0));
        }
        if (rowf > 11.5 || rowf < -0.5)
        {
            col *= 0.7;
        }
        if (kd == 6 && rowf < 11.5 && ly > lh - 2.5)
        {
            col = imod(floor(vp.x / 3.0), 2.0) < 0.5 ? vec3(0.1, 0.38, 0.14) : vec3(0.14, 0.44, 0.16);
        }
    }
    else if (kd == 5)
    {
        float brick = imod(vp.x + imod(floor(ly / 4.0), 2.0) * 4.0, 8.0);
        col = vec3(0.56, 0.5, 0.62);
        if (ly < 0.5 || ly > lh - 1.5 || brick < 0.5 || imod(ly, 4.0) < 0.5)
        {
            col = vec3(0.4, 0.36, 0.46);
        }
    }
    else if (kd == 1 || kd == 2)
    {
        col = tex.r > 0.88 ? vec3(0.25, 0.25, 0.29) : vec3(0.18, 0.18, 0.22);
        if (ly < 0.5)
        {
            if (j == 1)
            {
                col = vec3(0.7, 0.7, 0.72);
            }
            else if (imod(floor(vp.x / 4.0), 2.0) < 0.5)
            {
                col = vec3(0.85, 0.85, 0.65) * lum;
            }
        }
        if (j == 5 && ly > lh - 1.5)
        {
            col = vec3(0.7, 0.7, 0.72);
        }
    }
    else
    {
        col = vec3(0.08, 0.22, 0.55);
        if (imod(vp.x + floor(wt * 4.0) * dir + ly * 7.0, 13.0) < 2.0 && imod(ly, 3.0) < 0.5)
        {
            col = vec3(0.2, 0.4, 0.75);
        }
        if (tex.r > 0.985)
        {
            col = mix(col, vec3(1.0), 0.4 + 0.6 * pulse * bt);
        }
    }

    // Lane objects: one cell per pixel, one noise texel per cell (presence, length, colour).
    float al = dir * pc.x - v * wt;
    float cell = floor(al / cw);
    float oi = floor(al - cell * cw);
    vec4 n = noise((vec2(cell, float(j) * 11.0 + 5.0) + 0.5) / 256.0);
    float len = LMIN[j] + floor(n.g * 0.999 * (LRNG[j] + 1.0)) * (kd == 4 ? 8.0 : 1.0);
    bool road = kd == 1 || kd == 2;
    bool river = kd == 3 || kd == 4;
    bool has = (road && n.r < traffic) || river;
    float vy = ly - 2.0;
    float vhh = lh - 4.0;
    bool body = vy > -0.5 && vy < vhh - 0.5;
    bool edge = vy < 0.5 || vy > vhh - 1.5;
    bool inner = vy > 0.5 && vy < vhh - 1.5;
    bool wrow = vy > -1.5 && vy < vhh + 0.5 && !body;
    if (has && oi < len)
    {
        if (kd == 1)
        {
            // Car: wheels, body, roof, windscreen, rear window, head and tail lights.
            vec3 bc = hsv2rgb(vec3(n.b, 0.75, 0.95));
            if (wrow && (abs(oi - 1.5) < 1.0 || abs(oi - (len - 2.5)) < 1.0))
            {
                col = vec3(0.05);
            }
            if (body)
            {
                col = bc;
                if (inner && oi > 1.5 && oi < len - 2.5)
                {
                    col = bc * 0.7;
                }
                if (inner && abs(oi - (len - 3.0)) < 0.5)
                {
                    col = vec3(0.6, 0.85, 1.0);
                }
                if (inner && abs(oi - 2.0) < 0.5)
                {
                    col = vec3(0.4, 0.6, 0.8);
                }
                if (edge && oi > len - 1.5)
                {
                    col = vec3(1.0, 1.0, 0.6) * lum;
                }
                if (edge && oi < 0.5)
                {
                    col = vec3(0.9, 0.1, 0.1);
                }
            }
        }
        else if (kd == 2)
        {
            // Lorry: trailer with ribs and a coloured stripe, hitch, cab with windscreen.
            if (wrow && (abs(oi - 1.5) < 1.0 || abs(oi - (len - 8.5)) < 1.0 || abs(oi - (len - 2.0)) < 0.5))
            {
                col = vec3(0.05);
            }
            if (body)
            {
                if (oi > len - 4.5)
                {
                    col = hsv2rgb(vec3(n.b, 0.8, 0.9));
                    if (inner && abs(oi - (len - 2.0)) < 0.5)
                    {
                        col = vec3(0.6, 0.85, 1.0);
                    }
                    if (edge && oi > len - 1.5)
                    {
                        col = vec3(1.0, 1.0, 0.6) * lum;
                    }
                }
                else if (oi > len - 5.5)
                {
                    if (abs(vy - (vhh - 1.0) * 0.5) < 0.6)
                    {
                        col = vec3(0.1);
                    }
                }
                else
                {
                    col = imod(oi, 3.0) < 0.5 ? vec3(0.72, 0.72, 0.7) : vec3(0.86, 0.86, 0.82);
                    if (edge)
                    {
                        col = hsv2rgb(vec3(fract(n.b + 0.5), 0.6, 0.8));
                    }
                }
            }
        }
        else if (kd == 3)
        {
            // Log: bark edges, grain, light cut ends with a ring.
            if (body)
            {
                col = vec3(0.5, 0.3, 0.13);
                if (edge || imod(oi * 2.0 + vy * 3.0 + cell, 9.0) < 0.5)
                {
                    col = vec3(0.36, 0.2, 0.08);
                }
                if (oi < 0.5 || oi > len - 1.5)
                {
                    col = abs(vy - (vhh - 1.0) * 0.5) < 1.0 ? vec3(0.6, 0.4, 0.18) : vec3(0.85, 0.65, 0.4);
                }
            }
        }
        else
        {
            // Lily pads, 8 px each, with a notch and sometimes a flower.
            float pk = floor(oi / 8.0);
            vec2 dd = vec2(oi - pk * 8.0 - 3.5, vy - (vhh - 1.0) * 0.5);
            float flip = imod(pk + cell, 2.0) < 0.5 ? 1.0 : -1.0;
            float d2 = dot(dd, dd);
            bool notch = dd.x * flip > 0.0 && abs(dd.y) < 0.6;
            if (d2 < 12.5 && !notch)
            {
                col = d2 > 7.0 ? vec3(0.12, 0.45, 0.18) : vec3(0.2, 0.62, 0.25);
                if (imod(pk + cell, 3.0) < 0.5 && d2 < 1.0)
                {
                    col = vec3(1.0, 0.6, 0.8) * lum;
                }
            }
        }
    }

    // Two beetles, seven hops apart. A run is 14 hop units: start bank, 11 hops to the goal, 2 units of celebration.
    for (int ci = 0; ci < 2; ci++)
    {
        float fc = float(ci);
        float p = hc + fc * 7.0;
        float run = floor(p / 14.0);
        float u = p - run * 14.0;
        float uu = floor(u);
        float fu = u - uu;
        vec4 cn = noise((vec2(run, 60.0 + fc * 5.0) + 0.5) / 256.0);
        float xn = floor(vw * (0.25 + 0.5 * cn.r));
        float rw = min(uu, 11.0);
        int jr = int(rw + 0.5);
        float tl = (run * 14.0 + rw - fc * 7.0) * du;
        float xc = critx(jr, tl, wt, xn, du);
        float yb = oy + rw * lh + floor((lh - 8.0) * 0.5);
        float yc = yb;
        if (uu > 0.5 && uu < 11.5 && fu < 0.3)
        {
            float s = fu / 0.3;
            float xp = critx(jr - 1, tl - du, tl, xn, du);
            xc = floor(mix(xp, xc, s) + 0.5);
            yc = floor(mix(yb - lh, yb, s) + 0.5) + floor(12.0 * s * (1.0 - s));
        }
        bool vis = uu > 0.5 || fu > 0.4 || fract(fu * 10.0) < 0.5;
        float fr = imod(uu, 2.0);
        float code = bugspr(vp.x - xc, 7.0 - (vp.y - yc), fr);
        float cel = u - 11.3;
        vec3 shell = hsv2rgb(vec3(fc * 0.45 + (cel > 0.0 ? floor(u_time * 10.0) * 0.17 : 0.0), 0.85, 1.0)) * lum;
        if (vis && code > 0.5)
        {
            col = code < 1.5 ? shell : (code < 2.5 ? vec3(0.06, 0.05, 0.08) : (code < 3.5 ? vec3(0.15, 0.14, 0.2) : (code < 4.5 ? vec3(1.0) : mix(shell, vec3(1.0), 0.5))));
        }
        // Goal flash: an expanding ring around the beetle.
        if (cel > 0.0 && cel < 1.6)
        {
            float rr = cel * 10.0;
            float dr = length(pc - vec2(xc + 4.0, yc + 4.0));
            if (abs(dr - rr) < 0.75)
            {
                col = mix(vec3(1.0, 1.0, 0.7), shell, step(0.5, fract(u_time * 8.0)));
            }
        }
    }

    col = huerot(clamp(col, 0.0, 1.0), palet);
    col = floor(clamp(col, 0.0, 1.0) * 15.0 + 0.5) / 15.0;
    return vec4(col, 1.0);
}
