// @name Retro: race
// @type source
// @scale 0.1667
// @filter nearest
// @param speed 0 4 1 Speed
// @param bend 0 1 0.6 Turns
// @param hilly 0 1 0.5 Hills
// @param hue 0 1 0 Day / sunset / night
// @param traffic 0 1 0.6 Traffic
// @param pixsz 1 4 1 Pixel size
// @param pulse 0 1 0.5 Hit
// Pseudo-3D road seen from behind the player's car: striped road, bending curves, hills, sky with sun, mountains, roadside sprites, rival cars and the player's car.
// Three sin calls and no noise reads (one only at night, for stars); 6 roadside slots and 3 rival slots, each with an early-out. Heavy for this GPU, so it renders at one sixth size (160x90), which is its pixel grid anyway.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Blend three palette entries (day, sunset, night) by the weights in w.
vec3 pick(vec3 w, vec3 d, vec3 s, vec3 n)
{
    return d * w.x + s * w.y + n * w.z;
}

// Triangle wave 0..1..0 with period 1.
float tri(float x)
{
    return abs(fract(x) * 2.0 - 1.0);
}

// Car seen from behind on a 10x7 grid: 0 = nothing, 1 = body, 2 = tyre/shadow, 3 = tail light, 4 = window, 5 = roof, 6 = plate.
float carpix(float gx, float gy)
{
    if (gx < -0.5 || gx > 9.5 || gy < -0.5 || gy > 6.5)
    {
        return 0.0;
    }
    float mx = min(gx, 9.0 - gx);
    if (gy < 0.5)
    {
        return 2.0;
    }
    if (gy < 2.5)
    {
        return mx < 1.5 ? 2.0 : 1.0;
    }
    if (gy < 3.5)
    {
        if (mx < 0.5)
        {
            return 0.0;
        }
        if (mx < 2.5)
        {
            return 3.0;
        }
        return mx > 3.5 ? 6.0 : 1.0;
    }
    if (gy < 4.5)
    {
        return mx < 0.5 ? 0.0 : 1.0;
    }
    if (gy < 5.5)
    {
        return mx < 1.5 ? 0.0 : 4.0;
    }
    return mx < 2.5 ? 0.0 : 5.0;
}

vec3 carcol(float code, vec3 body, float lamp)
{
    if (code < 1.5)
    {
        return body;
    }
    if (code < 2.5)
    {
        return vec3(0.05, 0.05, 0.08);
    }
    if (code < 3.5)
    {
        return vec3(1.0, 0.15, 0.1) * lamp;
    }
    if (code < 4.5)
    {
        return vec3(0.15, 0.2, 0.35);
    }
    if (code < 5.5)
    {
        return body * 1.25;
    }
    return vec3(0.9, 0.9, 0.85);
}

// Roadside sprite on an 8x12 grid: rgb in xyz, alpha in w (0 = empty, 1 = lit by the ambient light, 2 = glowing).
// kind 0 = pine, 1 = lamp post, 2 = sign board.
vec4 objpix(float gx, float gy, float kind, float tint)
{
    if (gx < -0.5 || gx > 7.5 || gy < -0.5 || gy > 11.5)
    {
        return vec4(0.0);
    }
    float mx = min(gx, 7.0 - gx);
    if (kind < 0.5)
    {
        if (gy < 2.5)
        {
            return mx > 2.5 ? vec4(0.4, 0.25, 0.12, 1.0) : vec4(0.0);
        }
        float hw = (11.0 - gy) * 0.5 + 0.5;
        if (abs(gx - 3.5) <= hw)
        {
            float sh = 0.8 + 0.3 * step(0.5, mod(gy, 2.0)) + 0.12 * step(gx, 3.5);
            return vec4(0.1 * sh, 0.45 * sh, 0.15 * sh, 1.0);
        }
        return vec4(0.0);
    }
    if (kind < 1.5)
    {
        if (mx > 2.5 && gy < 9.5)
        {
            return vec4(0.5, 0.5, 0.55, 1.0);
        }
        if (gy > 9.5 && gx > 1.5 && gx < 4.5)
        {
            return vec4(1.0, 0.9, 0.5, 2.0);
        }
        return vec4(0.0);
    }
    if (mx > 2.5 && gy < 5.5)
    {
        return vec4(0.5, 0.5, 0.55, 1.0);
    }
    if (gy > 5.5 && gy < 10.5)
    {
        if (gx < 0.5 || gx > 6.5 || gy < 6.5 || gy > 9.5)
        {
            return vec4(0.95, 0.95, 0.9, 1.0);
        }
        if (gy > 7.5 && gy < 8.5 && gx > 1.5 && gx < 5.5)
        {
            return vec4(0.95, 0.95, 0.9, 1.0);
        }
        return vec4(hsv2rgb(vec3(tint, 0.8, 0.9)), 1.0);
    }
    return vec4(0.0);
}

vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / pixsz);
    vec2 vp = floor(uv * vres);
    float vw = vres.x;
    float vh = vres.y;
    float xc = vp.x + 0.5;
    float yc = vp.y + 0.5;
    float tz = u_time * speed;
    float bt = 1.0 - fract(u_beat);

    // Palette weights: 0 = day, 0.5 = sunset, 1 = night.
    float tod = hue * 2.0;
    vec3 w = vec3(max(1.0 - tod, 0.0), max(1.0 - abs(tod - 1.0), 0.0), max(tod - 1.0, 0.0));
    vec3 skyb = pick(w, vec3(0.62, 0.85, 1.0), vec3(1.0, 0.55, 0.25), vec3(0.08, 0.06, 0.25));
    vec3 skyt = pick(w, vec3(0.15, 0.4, 0.95), vec3(0.3, 0.12, 0.5), vec3(0.0, 0.0, 0.1));
    vec3 lt = pick(w, vec3(1.0), vec3(1.1, 0.8, 0.7), vec3(0.4, 0.45, 0.8));

    // Curve of the road (whole road bends together), horizon height with hills, background parallax.
    float curv = bend * (0.75 * sin(tz * 0.23) + 0.5 * sin(tz * 0.51 + 1.7));
    float hy = floor(vh * (0.52 + 0.06 * hilly * sin(u_time * 0.4)));
    float bgs = curv * vw * 0.15;
    float rwh = 0.42 * vw;

    vec3 col = vec3(0.0);
    if (yc > hy)
    {
        // Sky: dithered bands, stars at night, sun/moon with gaps, mountains, tree line.
        float t = (yc - hy) / max(vh - hy, 1.0);
        float band = floor(t * 6.0 + mod(vp.x + vp.y, 2.0) * 0.3);
        col = mix(skyb, skyt, clamp(band / 5.0, 0.0, 1.0));
        if (w.z > 0.05)
        {
            float st = noise(vec2(vp.x + floor(bgs * 0.5) + 0.5, vp.y + 0.5) / 256.0).r;
            col += vec3(step(0.975, st) * w.z * 0.8);
        }
        float sunr = vh * 0.15 * (1.0 + 0.07 * pulse * bt);
        vec2 sund = vec2(xc - (vw * 0.62 - bgs), yc - (hy + vh * 0.1));
        float gap = step(yc, hy + vh * 0.1 - 2.0) * step(mod(floor(yc), 4.0), 0.5);
        if (dot(sund, sund) < sunr * sunr && gap * (1.0 - w.z) < 0.5)
        {
            col = pick(w, vec3(1.0, 0.95, 0.6), vec3(1.0, 0.5, 0.15), vec3(0.85, 0.9, 1.0));
        }
        float ym = yc - hy;
        float xm = xc + bgs;
        float hm = floor(vh * 0.04 + vh * 0.16 * (0.65 * tri(xm / vw * 1.7 + 0.2) + 0.35 * tri(xm / vw * 4.3 + 0.6)));
        if (ym < hm)
        {
            vec3 mc = pick(w, vec3(0.35, 0.45, 0.7), vec3(0.5, 0.22, 0.45), vec3(0.08, 0.08, 0.22));
            col = mc * (1.0 + 0.3 * step(hm - ym, 2.0));
        }
        float xt = xc + bgs * 1.8;
        float ht = floor(vh * 0.03 + vh * 0.035 * tri(xt / vw * 9.0 + 0.1) * tri(xt / vw * 3.1));
        if (ym < ht)
        {
            col = pick(w, vec3(0.1, 0.38, 0.2), vec3(0.25, 0.18, 0.2), vec3(0.03, 0.08, 0.1));
        }
    }
    else
    {
        // Ground: n = 0 at the horizon, about 1 at the bottom row; z = depth (1 at the bottom).
        float d = hy - yc;
        float n = d / hy;
        float z = 1.0 / n;
        float ph = z * 3.5 + tz * 3.0;
        float fade = clamp((d - 4.0) / 10.0, 0.0, 1.0);
        float bnd = mix(0.5, mod(floor(ph), 2.0), fade);
        float fo = 1.0 - n;
        float cx = vw * 0.5 + curv * fo * fo * 0.45 * vw;
        float axr = abs(xc - cx) / (rwh * n);
        vec3 g1 = pick(w, vec3(0.22, 0.62, 0.22), vec3(0.4, 0.42, 0.16), vec3(0.04, 0.15, 0.1));
        col = mix(g1 * 0.8, g1, bnd);
        if (axr < 1.14)
        {
            col = mix(vec3(0.28, 0.28, 0.32), vec3(0.34, 0.34, 0.38), bnd) * lt * (1.0 + pulse * 0.25 * bt * bnd);
            if (axr > 1.0)
            {
                col = mix(vec3(0.9, 0.1, 0.08), vec3(0.95, 0.95, 0.95), bnd) * lt;
            }
            else if (fade > 0.5 && bnd > 0.5 && abs(axr - 0.33) < 0.03)
            {
                col = vec3(0.9, 0.9, 0.8) * lt;
            }
        }
        col = mix(col, skyb, clamp(0.75 - n * 1.8, 0.0, 0.75));
    }

    // Roadside objects: six depth slots, each repeats along the road; nearer ones win.
    float bz = 100.0;
    for (int s = 0; s < 6; s++)
    {
        float fs = float(s);
        float cu = fs / 6.0 + 0.04 - tz * 3.0 / 38.5;
        float u = fract(cu);
        float cyc = floor(cu);
        float zo = 0.6 + 11.0 * u;
        if (zo < bz)
        {
            float no = 1.0 / zo;
            float cs = vh * 0.04 * no;
            if (cs > 0.45)
            {
                float side = 1.0 - 2.0 * mod(fs + cyc, 2.0);
                float lat = 1.3 + 0.4 * fract(cyc * 0.618 + fs * 0.37);
                float fo = 1.0 - no;
                float sx = vw * 0.5 + curv * fo * fo * 0.45 * vw + side * lat * rwh * no;
                float yb = hy - hy * no;
                float gx = floor((xc - sx) / cs + 4.0);
                float gy = floor((yc - yb) / cs);
                if (gx > -0.5 && gx < 7.5 && gy > -0.5 && gy < 11.5)
                {
                    float kind = floor(fract(cyc * 0.37 + fs * 0.61) * 3.0);
                    vec4 o = objpix(gx, gy, kind, fract(cyc * 0.29 + fs * 0.17));
                    if (o.w > 0.5)
                    {
                        col = o.w > 1.5 ? o.xyz : o.xyz * lt;
                        bz = zo;
                    }
                }
            }
        }
    }

    // Rival cars: approach from the horizon slower than the road moves, grow, and slide out past the player.
    for (int r = 0; r < 3; r++)
    {
        float fr = float(r);
        if (traffic * 3.0 > fr + 0.001)
        {
            float cu = fr / 3.0 + 0.11 - tz * (0.045 + 0.012 * fr);
            float u = fract(cu);
            float cyc = floor(cu);
            float zr = 0.55 + 9.0 * u;
            float nr = 1.0 / zr;
            float hwr = rwh * nr;
            float cs = 0.04 * hwr;
            if (cs > 0.3)
            {
                float lane = (1.0 - 2.0 * floor(fract(cyc * 0.618 + fr * 0.31) * 2.0)) * 0.6;
                float fo = 1.0 - nr;
                float sx = vw * 0.5 + curv * fo * fo * 0.45 * vw + lane * hwr;
                float yb = hy - hy * nr;
                float code = carpix(floor((xc - sx) / cs + 5.0), floor((yc - yb) / cs));
                if (code > 0.5)
                {
                    vec3 body = hsv2rgb(vec3(fract(cyc * 0.37 + fr * 0.29 + 0.05), 0.75, 0.9)) * lt;
                    col = carcol(code, body, 1.0 + pulse * bt);
                }
            }
        }
    }

    // Player car: bottom centre, drifts against the curve, bobs one pixel.
    float cps = max(floor(vw * 0.0168 + 0.5), 1.0);
    float bob = step(0.5, fract(u_time * (1.0 + speed) * 1.3)) * step(0.01, speed);
    float pcx = vw * 0.5 + floor(-curv * vw * 0.035 + 0.5);
    float pby = floor(vh * 0.05) + bob;
    float pcode = carpix(floor((xc - pcx) / cps + 5.0), floor((yc - pby) / cps));
    if (pcode > 0.5)
    {
        col = carcol(pcode, vec3(0.95, 0.3, 0.08) * lt, 1.0 + pulse * bt * 1.5);
    }

    col = floor(clamp(col, 0.0, 1.0) * 15.0 + 0.5) / 15.0;
    return vec4(col, 1.0);
}
