// @name Retro: air raid
// @type source
// @scale 0.25
// @filter nearest
// @param speed 0 4 1 Step speed
// @param ncols 5 11 8 Column count
// @param hue 0 1 0.3 Color
// @param pixsz 1 2 1 Pixel size
// @param rlen 16 128 48 Lap length
// @param pulse 0 1 0.5 Hit
// @param fire 0 2 1 Shooting
// Fixed-screen arcade shooter: a 5-row formation of 8x8 bit-mask creatures stepping on the beat, a sliding cannon with shots, eroding shields and a bonus craft; members pop at noise-chosen beats.
// One noise read per pixel at most (formation, shields or stars), one cheap bit decode, four shot tests; quarter size.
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

// Cannon centre pixel at beat t.
float cannonx(float t, float gw)
{
    return floor(6.0 + (gw - 13.0) * tri(t * 0.07 + 0.2));
}

// Sprites are 8x8, mirrored left/right, so only the left 4 columns are stored: one hex digit per row (bit 3 = leftmost column),
// two 16-bit words per sprite (rows 0-3, rows 4-7; row 0 is the top). k: 0 beetle, 1 jelly, 2 bat, 3 pop. f: frame 0 or 1.
vec2 sprwords(float k, float f)
{
    if (k < 0.5)
    {
        return f < 0.5 ? vec2(8503.0, 57176.0) : vec2(16695.0, 57236.0);
    }
    if (k < 1.5)
    {
        return f < 0.5 ? vec2(6139.0, 62889.0) : vec2(6139.0, 62296.0);
    }
    if (k < 2.5)
    {
        return f < 0.5 ? vec2(36343.0, 12616.0) : vec2(6141.0, 38976.0);
    }
    return vec2(38176.0, 601.0);
}

// 1.0 when pixel (x, y) of the sprite is set (y = 0 is the top row).
float sprpix(vec2 w, float x, float y)
{
    float cx = x < 3.5 ? x : 7.0 - x;
    float word = y < 3.5 ? w.x : w.y;
    float rr = y < 3.5 ? y : y - 4.0;
    float dv = rr < 0.5 ? 4096.0 : (rr < 1.5 ? 256.0 : (rr < 2.5 ? 16.0 : 1.0));
    float nib = mod(floor(word / dv), 16.0);
    float bv = cx < 0.5 ? 8.0 : (cx < 1.5 ? 4.0 : (cx < 2.5 ? 2.0 : 1.0));
    return mod(floor(nib / bv), 2.0);
}

vec4 render(vec2 uv)
{
    // Game grid: integer-scaled pixels so sprites keep their 8x8 size on any resolution.
    vec2 vres = floor(u_res / pixsz);
    float sc = max(floor(vres.y / 100.0), 1.0);
    vec2 gres = floor(vres / sc);
    vec2 g = floor(uv * gres);
    float gw = gres.x;
    float gh = gres.y;
    float bt = 1.0 - fract(u_beat);
    float lite = 1.0 + pulse * 0.4 * bt;

    // Round clock in beats; the formation steps once per (beat * speed).
    float nc = floor(ncols + 0.5);
    float rd = floor(u_beat / rlen);
    float tb = u_beat - rd * rlen;
    float n = floor(tb * speed);
    float fr = mod(n, 2.0);

    // Formation geometry: sideways legs of rr steps (4 px each), a drop of 4 px at every turn (at most 3).
    float csx = clamp(floor((gw - 24.0) / nc), 9.0, 14.0);
    float csy = 10.0;
    float nrow = 5.0;
    float fw = nc * csx;
    float rr = max(floor((gw - fw - 12.0) / 4.0), 1.0);
    float leg = floor(n / rr);
    float w = n - leg * rr;
    float xs = mod(leg, 2.0) < 0.5 ? w : rr - w;
    float fox = 6.0 + xs * 4.0;
    float ftop = gh - 12.0 - min(leg, 3.0) * 4.0;
    float ybot = ftop - nrow * csy;

    // Player cannon.
    float cx = cannonx(u_beat, gw);
    if (g.y > 2.5 && g.y < 9.0)
    {
        float cly = g.y - 3.0;
        float cdx = abs(g.x - cx);
        bool cb = (cly < 2.5 && cdx < 4.5) || (cly < 3.5 && cdx < 1.5) || cdx < 0.5;
        if (cb)
        {
            return vec4(hsv2rgb(vec3(fract(hue + 0.33), 0.55, 0.95)), 1.0);
        }
    }

    // Shots: up to four in flight, each leaves from where the cannon was when it fired and ends at the formation.
    float fr0 = u_beat * fire;
    float sn0 = floor(fr0);
    if (fire > 0.02)
    {
        for (int s = 0; s < 4; s++)
        {
            float sn = sn0 - float(s);
            float tf = sn / fire;
            float shx = cannonx(tf, gw);
            float shy = floor(9.0 + (u_beat - tf) * 36.0);
            if (abs(g.x - shx) < 0.5 && g.y >= shy && g.y < shy + 3.0 && shy < ybot)
            {
                return vec4(1.0, 1.0, 0.85, 1.0);
            }
        }
    }

    // Bonus craft crossing the top every 28 beats, alternating direction.
    float sph = mod(u_beat, 28.0) / 28.0;
    if (sph < 0.3 && g.y > gh - 11.5 && g.y < gh - 5.5)
    {
        float prog = sph / 0.3;
        float flip = mod(floor(u_beat / 28.0), 2.0);
        float sxp = floor(mix(-16.0, gw + 2.0, flip < 0.5 ? prog : 1.0 - prog));
        float slx = g.x - sxp;
        float sly = g.y - (gh - 11.0);
        float sdx = abs(slx - 6.5);
        float shape = 0.0;
        if (slx > -0.5 && slx < 13.5)
        {
            if (sly < 0.5)
            {
                shape = (abs(sdx - 3.5) < 0.1 || sdx < 0.6) ? 1.0 : 0.0;
            }
            else if (sly < 1.5)
            {
                shape = 1.0;
            }
            else if (sly < 2.5)
            {
                shape = 2.0;
            }
            else if (sly < 3.5)
            {
                shape = sdx < 4.6 ? 1.0 : 0.0;
            }
            else if (sly < 4.5)
            {
                shape = sdx < 2.6 ? 1.0 : 0.0;
            }
            else
            {
                shape = sdx < 0.6 ? 1.0 : 0.0;
            }
        }
        if (shape > 0.5)
        {
            float lamp = step(mod(slx + floor(u_beat * 3.0), 4.0), 0.5);
            vec3 sbody = hsv2rgb(vec3(fract(hue + 0.55), 0.7, 0.95));
            vec3 slamp = hsv2rgb(vec3(fract(hue + 0.15), 0.3, 1.0));
            return vec4((shape > 1.5 && lamp > 0.5) ? slamp : sbody, 1.0);
        }
    }

    // Formation: one noise read gives each member its death beat inside the round.
    float fxx = g.x - fox;
    float fry = ftop - 1.0 - g.y;
    if (fxx >= 0.0 && fxx < fw && fry >= 0.0 && fry < nrow * csy)
    {
        float c = floor(fxx / csx);
        float r = floor(fry / csy);
        float ex = fxx - c * csx - floor((csx - 8.0) * 0.5);
        float ey = fry - r * csy - 1.0;
        if (ex > -0.5 && ex < 7.5 && ey > -0.5 && ey < 7.5)
        {
            vec4 nz = noise((vec2(c, r) + 0.5 + rd * vec2(3.0, 7.0)) / 256.0);
            float te = floor(rlen * (0.12 + 0.8 * nz.r));
            float kind = r < 0.5 ? 0.0 : (r < 2.5 ? 1.0 : 2.0);
            float shown = 0.0;
            vec2 wds = vec2(0.0);
            if (tb < te)
            {
                wds = sprwords(kind, fr);
                shown = 1.0;
            }
            else if (tb < te + 1.0)
            {
                wds = sprwords(3.0, 0.0);
                shown = 2.0;
            }
            if (shown > 0.5 && sprpix(wds, ex, ey) > 0.5)
            {
                vec3 fc = shown > 1.5 ? vec3(1.0, 0.95, 0.6) : hsv2rgb(vec3(fract(hue + kind * 0.17), 0.7, 1.0));
                return vec4(fc * lite, 1.0);
            }
        }
    }

    // Four shields with an arch notch; pixels erode as the round goes on.
    float by0 = floor(gh * 0.2);
    float bly = g.y - by0;
    if (bly > -0.5 && bly < 9.5)
    {
        float q4 = floor(gw * 0.25);
        float bi = floor(g.x / q4);
        float blx = g.x - bi * q4 - floor((q4 - 18.0) * 0.5);
        float inset = bly > 8.5 ? 3.0 : (bly > 7.5 ? 1.0 : 0.0);
        bool notch = bly < 2.5 && blx > 4.5 && blx < 12.5;
        if (bi < 3.5 && blx >= inset && blx < 18.0 - inset && !notch)
        {
            vec4 en = noise((g + 0.5 + rd * vec2(13.0, 29.0)) / 256.0);
            if (en.r > 0.05 + 0.5 * tb / rlen)
            {
                return vec4(hsv2rgb(vec3(fract(hue + 0.3), 0.6, 0.85)) * lite, 1.0);
            }
        }
    }

    // Ground strip, then the starry background.
    if (g.y < 2.0)
    {
        return vec4(hsv2rgb(vec3(fract(hue + 0.33), 0.5, 0.45)) * lite, 1.0);
    }
    float st = noise((g + 0.5 + vec2(31.0, 77.0)) / 256.0).r;
    float tw = step(0.5, fract(st * 40.0 + u_beat * 0.25));
    vec3 bg = vec3(0.01, 0.01, 0.04) + vec3(0.7, 0.7, 0.9) * step(0.985, st) * (0.4 + 0.6 * tw);
    return vec4(bg, 1.0);
}
