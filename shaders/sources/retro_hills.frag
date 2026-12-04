// @name Retro: hills
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 4 1 Speed
// @param hillh 0 1 0.6 Hill height
// @param cks 4 24 12 Block size
// @param hue 0 1 0.08 Ground color
// @param sky 0 1 0.5 Sky
// @param pulse 0 1 0.5 Hit per beat
// Fast side-scroller: checkered rolling ground that follows sine hills, striped middle hills, far hills, floating dot rings, simple palm poles.
// Four sine calls per pixel (two more only next to a pole) and two noise reads; half size with 3x3 pixel blocks.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 rn4(vec2 tile)
{
    return noise((tile + 0.5) / 256.0);
}

// Height of the foreground ground at column x, in whole pixels.
float hfun(float x, float base, float amp)
{
    return floor(base + amp * (0.65 * sin(x * 0.05) + 0.35 * sin(x * 0.13 + 1.0)));
}

vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / 3.0);
    vec2 vp = floor(uv * vres);
    float vh = vres.y;
    float sc = floor(u_time * speed * 50.0);
    float bt = 1.0 - fract(u_beat);
    float nd = clamp(sky * 2.0, 0.0, 1.0);
    float dsk = clamp(sky * 2.0 - 1.0, 0.0, 1.0);
    float dk = clamp(sky * 3.0, 0.0, 1.0);
    vec3 lc = vec3(mix(0.35, 1.0, dk)) * mix(vec3(1.0), vec3(1.15, 0.8, 0.65), dsk);

    // Sky: six dithered bands.
    vec3 top = mix(mix(vec3(0.03, 0.03, 0.18), vec3(0.15, 0.4, 0.95), nd), vec3(0.28, 0.12, 0.5), dsk);
    vec3 bot = mix(mix(vec3(0.15, 0.08, 0.35), vec3(0.62, 0.85, 1.0), nd), vec3(1.0, 0.55, 0.2), dsk);
    float band = floor(vp.y / vh * 6.0 + mod(vp.x + vp.y, 2.0) * 0.3);
    vec3 col = mix(bot, top, clamp(band / 5.0, 0.0, 1.0));

    // Floating rings of dots, one per 70-pixel cell, swelling on the beat.
    float xr = vp.x + floor(sc * 0.7);
    float rc = floor(xr / 70.0);
    vec4 rr = rn4(vec2(rc, 80.0));
    vec2 rd = vec2(xr - rc * 70.0 - 35.0, vp.y - floor(vh * (0.6 + 0.3 * rr.g)));
    float rad = 6.0 + floor(rr.b * 5.0) + floor(pulse * 2.0 * bt);
    float onr = step(rr.r, 0.65) * step(abs(dot(rd, rd) - rad * rad), rad * 2.2) * step(mod(rd.x + rd.y * 2.0, 3.0), 0.5);
    col = mix(col, vec3(1.0, 0.85, 0.2), onr);

    // Far hills: flat, slow.
    float xf = vp.x + floor(sc * 0.2);
    float hf = floor(vh * (0.4 + 0.06 * hillh) + vh * 0.1 * hillh * sin(xf * 0.03 + 2.0));
    if (vp.y < hf)
    {
        col = vec3(0.35, 0.5, 0.75) * lc * (1.0 + 0.25 * step(hf - vp.y, 1.5));
    }

    // Middle hills: vertical stripes.
    float xm = vp.x + floor(sc * 0.45);
    float hm = floor(vh * 0.3 + vh * 0.12 * hillh * sin(xm * 0.045 + 4.0));
    if (vp.y < hm)
    {
        vec3 mc = mix(vec3(0.2, 0.55, 0.55), vec3(0.14, 0.44, 0.5), mod(floor(xm / (cks * 0.8)), 2.0));
        col = mc * lc * (1.0 + 0.25 * step(hm - vp.y, 1.5));
    }

    // Foreground: the checker is laid out along the contour of the hill (columns by x, rows by depth).
    float x = vp.x + sc;
    float amp = vh * 0.2 * hillh;
    float hn = hfun(x, vh * 0.2, amp);
    float dn = hn - 1.0 - vp.y;
    if (dn > -0.5)
    {
        float cxn = floor(x / cks);
        float cyn = floor(dn / cks);
        float par = mod(cxn + cyn, 2.0);
        vec3 gcol = hsv2rgb(vec3(hue, 0.65, mix(0.78, 0.55, par)));
        if (dn < 2.5)
        {
            gcol = hsv2rgb(vec3(hue + 0.25, 0.7, mix(0.95, 0.7, mod(cxn, 2.0))));
        }
        col = gcol * lc;
    }

    // Palm poles: at most one per 60-pixel cell; its own ground height is only computed next to the pole.
    float pc = floor(x / 60.0);
    vec4 pr = rn4(vec2(pc, 81.0));
    float dxp = x - (pc * 60.0 + 10.0 + floor(pr.g * 40.0));
    if (pr.r < 0.6 && abs(dxp - 0.5) < 7.5)
    {
        float hp = hfun(x - dxp, vh * 0.2, amp);
        float yy = vp.y - hp;
        float fy = yy - 13.0;
        float stem = step(-0.5, dxp) * step(dxp, 1.5) * step(0.0, yy) * step(yy, 12.5);
        float frond = step(0.0, fy) * step(fy, 3.5) * step(abs(dxp - 0.5) + 0.01, 7.5 - fy * 2.0);
        vec3 stc = vec3(0.6, 0.35, 0.15) * (1.0 + 0.25 * step(mod(yy, 3.0), 0.5));
        vec3 frc = vec3(0.2, 0.7, 0.2) * (1.0 + 0.3 * step(fy, 0.5));
        col = mix(col, stc * lc, stem);
        col = mix(col, frc * lc, frond);
    }
    col = floor(clamp(col, 0.0, 1.0) * 7.0 + 0.5) / 7.0;
    return vec4(col, 1.0);
}
