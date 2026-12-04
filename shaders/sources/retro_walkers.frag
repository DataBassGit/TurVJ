// @name Retro: marchers
// @type source
// @scale 0.5
// @param pixsz 2 6 3 Pixel size
// @param speed 0 4 1 Speed
// @param dens 0 1 0.6 Density
// @param hue 0 1 0.1 Color
// @param rowsn 2 7 5 Row count
// Rows of tiny 4x6 stick walkers marching up and down stair-stepped ramps, every other row in the opposite direction.
// One noise read and a little arithmetic per pixel (one walker slot per 8-pixel cell), so it is cheap.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Stair-stepped ramp: height in pixels of the ground at screen column x (par shifts the peak by half a screen).
float rampy(float x, float vw, float par, float maxh)
{
    float xn = x / vw + 0.5 * par;
    return 1.0 + floor(maxh * (1.0 - abs(2.0 * fract(xn) - 1.0)));
}

// 4x6 walker: 0 = nothing, 1 = body, 2 = eye. fr selects one of two poses.
float walkpix(vec2 s, float fr)
{
    float x = s.x;
    float y = s.y;
    if (x < -0.5 || x > 3.5 || y < -0.5 || y > 5.5)
    {
        return 0.0;
    }
    bool mid = x > 0.5 && x < 2.5;
    if (y > 3.5)
    {
        if (y < 4.5 && x > 1.5 && x < 2.5)
        {
            return 2.0;
        }
        return mid ? 1.0 : 0.0;
    }
    if (y > 2.5)
    {
        return (fr < 0.5 || mid) ? 1.0 : 0.0;
    }
    if (y > 1.5)
    {
        return (fr > 0.5 || mid) ? 1.0 : 0.0;
    }
    if (y > 0.5)
    {
        return mid ? 1.0 : 0.0;
    }
    bool feet = fr < 0.5 ? (x < 0.5 || x > 2.5) : mid;
    return feet ? 1.0 : 0.0;
}

vec4 render(vec2 uv)
{
    vec2 vres = floor(u_res / pixsz);
    vec2 vp = floor(uv * vres);
    float nr = floor(rowsn + 0.5);
    float rh = floor(vres.y / nr);
    float ri = floor(vp.y / rh);
    float ly = vp.y - ri * rh;
    float par = mod(ri, 2.0);
    float dir = 1.0 - 2.0 * par;
    float maxh = max(min(floor(rh * 0.4), rh - 8.0), 1.0);
    float stepc = floor(u_time * speed * 12.0);

    // Background and terrain of this row.
    vec3 col = mix(vec3(0.04, 0.04, 0.12), vec3(0.08, 0.05, 0.16), par);
    if (ri > nr - 0.5)
    {
        return vec4(col, 1.0);
    }
    float gh = rampy(vp.x, vres.x, par, maxh);
    if (ly < gh)
    {
        vec3 tc = hsv2rgb(vec3(fract(0.28 + ri * 0.11), 0.55, 0.45));
        col = tc * (1.0 + 0.5 * step(gh - 1.5, ly));
    }

    // Walker slots: cells of 8 pixels that travel with the march.
    float shf = dir * stepc;
    float wq = vp.x - shf;
    float cidx = floor(wq / 8.0);
    float lx = wq - cidx * 8.0 - 2.0;
    vec4 r = noise(vec2(cidx + 0.5, ri * 3.0 + 5.5) / 256.0);
    float xc = cidx * 8.0 + 3.5 + shf;
    float foot = rampy(xc, vres.x, par, maxh);
    float sx = dir > 0.0 ? lx : 3.0 - lx;
    float fr = mod(floor(stepc / 3.0) + floor(r.g * 2.0), 2.0);
    float wv = walkpix(vec2(sx, ly - foot), fr);
    if (r.r < dens && wv > 0.5)
    {
        vec3 wc = hsv2rgb(vec3(hue + floor(r.b * 4.0) * 0.07, 0.8, 1.0));
        col = wv > 1.5 ? vec3(0.05, 0.05, 0.1) : wc;
    }
    return vec4(col, 1.0);
}
