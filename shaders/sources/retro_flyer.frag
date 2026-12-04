// @name Retro: airplane
// @type source
// @scale 0.1667
// @filter nearest
// @param speed 0 3 1 Speed
// @param enemies 0 1 0.7 Enemy density
// @param fire 0 1 0.5 Fire rate
// @param hue 0 1 0 Color
// @param wobble 0 1 0.6 Pitch wobble
// @param pixsz 1 4 1 Pixel size
// @param pulse 0 1 0.5 Hit
// @param night 0 1 0 Day / night
// Side-scrolling propeller biplane with parallax mountains, hills, fields, houses, trees and clouds; enemy planes and balloons fly in and are shot down on a fixed schedule.
// No trig and no noise reads except stars at night; four enemy slots plus one bullet lookup per pixel (closed form, no state), rendered at one sixth size (160x90), which is its pixel grid anyway.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Cheap hash of a float to 0..1.
float hsh(float x)
{
    x = fract(x * 0.1031);
    x *= x + 33.33;
    return fract(x * (x + x));
}

float tri(float x)
{
    return abs(fract(x) * 2.0 - 1.0);
}

float sm(float t)
{
    return t * t * (3.0 - 2.0 * t);
}

// Player altitude as a fraction of the frame height: smooth, trig-free (wb = wobble amount).
float ypl(float t, float wb)
{
    float a = sm(tri(t * 0.07)) * 2.0 - 1.0;
    float b = sm(tri(t * 0.17 + 0.3)) * 2.0 - 1.0;
    float c = sm(tri(t * 0.45 + 0.7)) * 2.0 - 1.0;
    return 0.58 + wb * (0.14 * a + 0.07 * b + 0.03 * c);
}

// Height of the near ground in whole pixels at world column x.
float gfun(float x, float vw, float vh)
{
    return floor(vh * (0.05 + 0.03 * sm(tri(x / vw * 1.6 + 0.2))));
}

// Player biplane facing right, 18x8 grid. Codes: 1 body, 2 body shade, 3 wing, 4 pilot, 5 propeller blade, 6 spinner, 7 wheel, 8 strut.
float planepix(float gx, float gy, float fr)
{
    if (gx < -0.5 || gx > 17.5 || gy < -0.5 || gy > 7.5)
    {
        return 0.0;
    }
    if (gx > 16.5)
    {
        bool bl = fr < 0.5 || (gy > 1.5 && gy < 5.5);
        return bl ? 5.0 : 0.0;
    }
    if (gx > 15.5)
    {
        return (gy > 2.5 && gy < 4.5) ? 6.0 : 0.0;
    }
    if (gx < 2.5)
    {
        if (gy > 3.5 && gy < 4.5)
        {
            return 1.0;
        }
        if (gx < 1.5 && gy > 4.5 && gy < 6.5)
        {
            return 3.0;
        }
        return 0.0;
    }
    if (gy > 2.5 && gy < 4.5)
    {
        return gy < 3.5 ? 2.0 : 1.0;
    }
    if (gy > 6.5)
    {
        return (gx > 4.5 && gx < 14.5) ? 3.0 : 0.0;
    }
    if (gy > 4.5)
    {
        if ((gx > 5.5 && gx < 6.5) || (gx > 12.5 && gx < 13.5))
        {
            return 8.0;
        }
        if (gy < 5.5 && gx > 8.5 && gx < 10.5)
        {
            return 4.0;
        }
        return 0.0;
    }
    if (gy > 1.5)
    {
        return (gx > 4.5 && gx < 13.5) ? 3.0 : 0.0;
    }
    if (gy > 0.5)
    {
        return ((gx > 7.5 && gx < 8.5) || (gx > 9.5 && gx < 10.5)) ? 8.0 : 0.0;
    }
    return (gx > 7.5 && gx < 10.5) ? 7.0 : 0.0;
}

// Enemy monoplane facing left, 14x7 grid, same codes as the biplane.
float foepix(float gx, float gy, float fr)
{
    if (gx < -0.5 || gx > 13.5 || gy < -0.5 || gy > 6.5)
    {
        return 0.0;
    }
    if (gx < 0.5)
    {
        bool bl = fr < 0.5 || (gy > 1.5 && gy < 4.5);
        return bl ? 5.0 : 0.0;
    }
    if (gx < 1.5)
    {
        return (gy > 1.5 && gy < 3.5) ? 6.0 : 0.0;
    }
    if (gx > 11.5)
    {
        if (gy > 3.5 && gy < 5.5)
        {
            return 3.0;
        }
        if (gy > 2.5 && gy < 3.5)
        {
            return 1.0;
        }
        if (gy > 1.5 && gy < 2.5 && gx < 12.5)
        {
            return 2.0;
        }
        return 0.0;
    }
    if (gy > 1.5 && gy < 3.5)
    {
        return gy < 2.5 ? 2.0 : 1.0;
    }
    if (gy > 3.5)
    {
        if (gy < 4.5 && gx > 2.5 && gx < 5.5)
        {
            return 4.0;
        }
        if (gy < 4.5 && gx > 5.5 && gx < 9.5)
        {
            return 3.0;
        }
        return 0.0;
    }
    if (gy > 0.5)
    {
        return (gx > 4.5 && gx < 10.5) ? 3.0 : 0.0;
    }
    return (gx > 6.5 && gx < 9.5) ? 3.0 : 0.0;
}

// Balloon enemy, 9x13 grid. Codes: 1 and 3 envelope stripes, 7 basket, 8 ropes.
float balpix(float gx, float gy)
{
    if (gx < -0.5 || gx > 8.5 || gy < -0.5 || gy > 12.5)
    {
        return 0.0;
    }
    float dx = gx - 4.0;
    if (gy < 1.5)
    {
        return abs(dx) < 1.5 ? 7.0 : 0.0;
    }
    if (gy < 3.5)
    {
        float rx = gy < 2.5 ? 1.0 : 2.0;
        return abs(abs(dx) - rx) < 0.5 ? 8.0 : 0.0;
    }
    float dy = gy - 8.0;
    if (dx * dx + dy * dy > 20.0)
    {
        return 0.0;
    }
    return mod(floor(gx / 2.0), 2.0) < 0.5 ? 1.0 : 3.0;
}

vec3 planecol(float code, vec3 body, vec3 wing)
{
    if (code < 1.5)
    {
        return body;
    }
    if (code < 2.5)
    {
        return body * 0.7;
    }
    if (code < 3.5)
    {
        return wing;
    }
    if (code < 4.5)
    {
        return vec3(0.95, 0.75, 0.55);
    }
    if (code < 5.5)
    {
        return vec3(0.75, 0.75, 0.8);
    }
    if (code < 6.5)
    {
        return vec3(0.95, 0.85, 0.25);
    }
    if (code < 7.5)
    {
        return vec3(0.1, 0.1, 0.12);
    }
    return vec3(0.3, 0.25, 0.22);
}

vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / pixsz);
    vec2 vp = floor(uv * vres);
    float vw = vres.x;
    float vh = vres.y;
    float xc = vp.x + 0.5;
    float yc = vp.y + 0.5;
    float gt = u_time * speed;
    float bt = 1.0 - fract(u_beat);
    float scr = gt * vw * 0.18;
    float csz = max(floor(vh / 72.0 + 0.5), 1.0);
    vec3 ntint = mix(vec3(1.0), vec3(0.55, 0.65, 1.1), night);
    float dv = mix(1.0, 0.32, night);
    float nlit = mix(1.0, 0.75, night);

    // Sky: dithered bands, stars at night, sun or moon.
    float band = floor(yc / vh * 7.0 + mod(vp.x + vp.y, 2.0) * 0.3);
    vec3 skyb = mix(vec3(0.72, 0.9, 1.0), vec3(0.1, 0.12, 0.3), night);
    vec3 skyt = mix(vec3(0.2, 0.5, 0.95), vec3(0.01, 0.02, 0.1), night);
    vec3 col = mix(skyb, skyt, clamp(band / 6.0, 0.0, 1.0));
    if (night > 0.3)
    {
        float sn = noise(vec2(vp.x + 0.5, vp.y + 0.5) / 256.0).r;
        col += vec3(step(0.985, sn) * night);
    }
    vec2 sund = vec2(xc - vw * 0.8, yc - vh * 0.78);
    float sunr = vh * 0.09 * (1.0 + 0.12 * pulse * bt);
    if (dot(sund, sund) < sunr * sunr)
    {
        col = mix(vec3(1.0, 0.95, 0.55), vec3(0.88, 0.92, 1.0), night);
    }

    // Clouds: at most one per 0.34-screen cell, a stepped dome with a flat shaded bottom.
    float xcl = vp.x + floor(scr * 0.06);
    float cwd = max(floor(vw * 0.34), 20.0);
    float cci = floor(xcl / cwd);
    float ch1 = hsh(cci * 3.1 + 5.7);
    if (ch1 < 0.78)
    {
        float ch2 = hsh(cci * 1.9 + 9.1);
        float ch3 = hsh(cci * 4.3 + 2.2);
        float ccx = cci * cwd + cwd * (0.3 + 0.4 * ch2);
        float chw = cwd * (0.16 + 0.1 * ch1);
        float cdx = (xcl - ccx) / chw;
        float cy0 = floor(vh * (0.6 + 0.28 * ch3));
        float ctop = floor(vh * 0.06 * (1.0 - cdx * cdx) + 1.5 * tri(cdx * 2.5 + 0.3));
        if (abs(cdx) < 1.0 && vp.y >= cy0 && vp.y < cy0 + ctop)
        {
            vec3 cc = mix(vec3(1.0), vec3(0.35, 0.4, 0.6), night);
            col = vp.y < cy0 + 1.0 ? cc * 0.82 : cc;
        }
    }

    // Far mountains with snow caps (slowest layer).
    float xm = vp.x + floor(scr * 0.1);
    float hm = floor(vh * (0.2 + 0.18 * (0.65 * tri(xm / vw * 1.3 + 0.2) + 0.35 * tri(xm / vw * 3.7 + 0.5))));
    if (yc < hm)
    {
        vec3 mc = mix(vec3(0.5, 0.6, 0.78), vec3(0.1, 0.12, 0.28), night);
        col = mc * (1.0 + 0.25 * step(hm - yc, 2.0));
        if (hm - yc < 3.0 && hm > vh * 0.33)
        {
            col = mix(vec3(0.95), vec3(0.6, 0.65, 0.85), night);
        }
    }

    // Rounded hills.
    float xhl = vp.x + floor(scr * 0.3);
    float hh = floor(vh * (0.1 + 0.07 * (0.6 * sm(tri(xhl / vw * 1.1 + 0.1)) + 0.4 * sm(tri(xhl / vw * 2.9 + 0.4)))));
    if (yc < hh)
    {
        col = hsv2rgb(vec3(fract(hue + 0.3), 0.5, 0.5 * dv)) * ntint * (1.0 + 0.3 * step(hh - yc, 1.5));
    }

    // Near ground: patchwork fields that flash on the beat.
    float xgn = vp.x + floor(scr * 0.9);
    float gh = gfun(xgn, vw, vh);
    if (yc < gh)
    {
        float chk = mod(floor(xgn / 10.0) + floor(yc / 3.0), 2.0);
        vec3 gc = hsv2rgb(vec3(fract(hue + 0.22), 0.6, mix(0.6, 0.5, chk) * dv)) * ntint;
        col = gc * (1.0 + pulse * 0.2 * bt * chk) * (1.0 + 0.25 * step(gh - yc, 1.5));
    }

    // Houses and trees: one slot per cell on the near ground.
    float cellw = max(floor(vw * 0.14), 16.0 * csz);
    float oci = floor(xgn / cellw);
    float oh1 = hsh(oci * 1.7 + 2.3);
    if (oh1 < 0.8)
    {
        float oh2 = hsh(oci * 2.9 + 6.1);
        float ocx = oci * cellw + floor(cellw * (0.5 + 0.3 * (oh2 - 0.5)));
        float ybs = gfun(ocx, vw, vh) - 1.0;
        float ogy = floor((vp.y - ybs) / csz);
        if (oh1 < 0.35)
        {
            float hgx = floor((xgn - ocx) / csz + 5.0);
            if (hgx > -0.5 && hgx < 9.5 && ogy > -0.5 && ogy < 7.5)
            {
                float hdx = abs(hgx - 4.5);
                if (ogy > 4.5)
                {
                    if (hdx < 4.6 - (ogy - 5.0) * 1.25)
                    {
                        col = vec3(0.7, 0.22, 0.15) * dv * ntint;
                    }
                }
                else
                {
                    col = hsv2rgb(vec3(fract(oh2 * 3.0), 0.3, 0.92 * dv)) * ntint;
                    if (hgx > 3.5 && hgx < 5.5 && ogy < 2.5)
                    {
                        col = vec3(0.3, 0.17, 0.1) * dv;
                    }
                    if (ogy > 1.5 && ogy < 3.5 && ((hgx > 0.5 && hgx < 2.5) || (hgx > 6.5 && hgx < 8.5)))
                    {
                        col = mix(vec3(0.4, 0.6, 0.85), vec3(1.0, 0.85, 0.35), night);
                    }
                }
            }
        }
        else
        {
            float tgx = floor((xgn - ocx) / csz + 3.5);
            if (tgx > -0.5 && tgx < 6.5 && ogy > -0.5 && ogy < 8.5)
            {
                if (ogy < 2.5)
                {
                    if (tgx > 2.5 && tgx < 3.5)
                    {
                        col = vec3(0.4, 0.25, 0.12) * dv;
                    }
                }
                else
                {
                    float tdx = tgx - 3.0;
                    float tdy = ogy - 5.5;
                    if (tdx * tdx + tdy * tdy * 1.3 <= 10.0)
                    {
                        float lit = (tdx < 0.0 && tdy > 0.0) ? 1.25 : 1.0;
                        col = hsv2rgb(vec3(fract(hue + 0.3 + oh2 * 0.05), 0.7, 0.5 * dv)) * ntint * lit;
                    }
                }
            }
        }
    }

    // Shooting schedule. The player fires every tb seconds (game time); the bullet is found in closed form from this pixel's column.
    float shoot = step(0.04, fire);
    float tb = 1.0 / (0.72 + 4.4 * fire);
    float pcx = floor(vw * 0.2);
    float xg = pcx + 9.0 * csz;
    float vb = vw * 0.9;
    float bon = 0.0;
    float nb = 0.0;
    if (shoot > 0.5 && xc > xg)
    {
        float mb = (gt - (xc - xg) / vb) / tb;
        nb = floor(mb + 0.5);
        if (abs((mb - nb) * tb * vb) <= 2.0 * csz)
        {
            float browb = floor(vh * ypl(nb * tb, wobble));
            if (abs(floor((vp.y - browb) / csz)) < 0.5)
            {
                bon = 1.0;
            }
        }
    }

    // Enemies: four slots, each cycle of 6 seconds. The enemy flies in from the right and is hit exactly when the chosen bullet reaches it.
    float fr2 = mod(floor(u_time * 14.0), 2.0);
    for (int s = 0; s < 4; s++)
    {
        float fs = float(s);
        float cc = gt / 6.0 + fs * 0.25;
        float kk = floor(cc);
        float tau = (cc - kk) * 6.0;
        float sdd = kk * 4.0 + fs;
        if (hsh(sdd * 1.37 + 0.11) < enemies)
        {
            float h2 = hsh(sdd * 2.71 + 3.3);
            float h3 = hsh(sdd * 0.93 + 7.7);
            float h4 = hsh(sdd * 1.77 + 11.1);
            float gt0 = gt - tau;
            float xhit = floor(vw * (0.48 + 0.34 * h2));
            float nh = floor((gt0 + 3.3) / tb);
            float tauh = nh * tb + (xhit - xg) / vb - gt0;
            float prowh = floor(vh * ypl(nh * tb, wobble));
            float yst = floor(vh * (0.4 + 0.45 * h3));
            float xs = vw + 8.0 * csz;
            float fp = clamp(tau / tauh, 0.0, 1.0);
            float ye = floor(mix(yst, prowh, fp));
            float xe = floor(mix(xs, xhit, fp));
            float alive = step(tau, tauh);
            if (shoot < 0.5)
            {
                xe = floor(mix(xs, -8.0 * csz, tau / 5.4));
                alive = step(tau, 5.4);
            }
            if (alive > 0.5)
            {
                float code = 0.0;
                if (h4 < 0.4)
                {
                    code = balpix(floor((xc - xe) / csz + 4.5), floor((vp.y - ye) / csz + 8.0));
                }
                else
                {
                    code = foepix(floor((xc - xe) / csz + 7.0), floor((vp.y - ye) / csz + 3.0), fr2);
                }
                if (code > 0.5)
                {
                    vec3 body = hsv2rgb(vec3(fract(hue + 0.55 + h4 * 0.1), 0.55, 0.75)) * nlit;
                    vec3 wing = vec3(0.32, 0.32, 0.38);
                    if (h4 < 0.4)
                    {
                        body = hsv2rgb(vec3(fract(hue + 0.08 + h3 * 0.15), 0.75, 0.9)) * nlit;
                        wing = vec3(0.95, 0.92, 0.8) * nlit;
                    }
                    col = planecol(code, body, wing);
                }
            }
            if (shoot > 0.5)
            {
                // The bullet that scores this hit disappears at the target.
                if (bon > 0.5 && nb == nh && xc > xhit)
                {
                    bon = 0.0;
                }
                // Four explosion frames, 0.225 s each.
                if (tau >= tauh && tau < tauh + 0.9)
                {
                    float ef = floor((tau - tauh) / 0.225);
                    float exd = xc - xhit;
                    float eyd = yc - (prowh + 0.5 * csz);
                    float d2 = exd * exd + eyd * eyd;
                    float er = csz * (3.0 + 2.5 * ef);
                    if (d2 < er * er)
                    {
                        float q = d2 / (er * er);
                        vec3 ec = vec3(0.85, 0.2, 0.08);
                        if (q < 0.6)
                        {
                            ec = vec3(1.0, 0.65, 0.1);
                        }
                        if (q < 0.25)
                        {
                            ec = ef < 1.5 ? vec3(1.0, 1.0, 0.8) : vec3(1.0, 0.6, 0.15);
                        }
                        if (ef > 2.5)
                        {
                            ec = vec3(0.3, 0.2, 0.18);
                        }
                        float dith = mod(floor(xc) + floor(yc), 2.0);
                        if (ef < 2.5 || (dith < 0.5 && q > 0.2))
                        {
                            col = ec;
                        }
                    }
                }
            }
        }
    }
    if (bon > 0.5)
    {
        col = vec3(1.0, 0.95, 0.5);
    }

    // Player biplane with a two-frame propeller.
    float prow = floor(vh * ypl(gt, wobble));
    float pgx = floor((xc - pcx) / csz + 9.0);
    float pgy = floor((vp.y - prow) / csz + 4.0);
    float pcode = planepix(pgx, pgy, fr2);
    if (pcode > 0.5)
    {
        vec3 pbody = hsv2rgb(vec3(fract(hue), 0.8, 0.95)) * nlit;
        vec3 pwing = hsv2rgb(vec3(fract(hue + 0.13), 0.7, 1.0)) * nlit;
        col = planecol(pcode, pbody, pwing);
    }

    col = floor(clamp(col, 0.0, 1.0) * 15.0 + 0.5) / 15.0;
    return vec4(col, 1.0);
}
