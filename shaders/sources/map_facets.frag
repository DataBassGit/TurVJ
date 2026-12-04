// @name Mapping: rotating tiles
// @type source
// @scale 0.5
// @prepare
// @param count 2 5 4 Tile count
// @param size 0.4 1.5 1 Size
// @param speed -3 3 1 Speed
// @param hue 0 1 0.08 Hue
// @param spread 0 1 0.12 Hue spread
// @param persp 0 1 0.5 Perspective
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Up to five flat plates of different sizes and proportions around the centre, drawn back to front. Each one turns on its own axis
// in fake 3D: its width follows the cosine of its own angle (edge-on it becomes a thin line, the back side is darker) and the
// near edge grows taller with a little perspective. All trigonometry, the half widths and the perspective slopes are worked out once
// per frame in prepare(): each plate gets one vec4 (orbit offset x, y, signed half width, height slope across the width).
// Per pixel: up to five rectangle tests that blend only (hue, shade, coverage), then a single colour conversion; no texture reads.

#ifdef TV_VERTEX

vec4 mk(float w, float ph, float rad, float hx)
{
    float a = mod(u_time * speed * w + ph, 6.2831853);
    float o = mod(u_time * speed * 0.3 * w + ph * 2.0, 6.2831853);
    float cs = cos(a);
    float sg = cs < 0.0 ? -1.0 : 1.0;
    float wa = max(size * hx * abs(cs), 0.002);
    return vec4(rad * cos(o), rad * sin(o), sg * wa, persp * 0.45 * sin(a) * sg / wa);
}

void prepare()
{
    k0 = mk(0.55, 0.0, 0.0, 0.62);
    k1 = mk(-0.71, 1.3, 0.04 * size, 0.30);
    k2 = mk(0.43, 2.6, 0.08 * size, 0.46);
    k3 = mk(-0.87, 3.9, 0.12 * size, 0.22);
    k4 = mk(0.62, 5.2, 0.16 * size, 0.30);
}

#else

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// One plate laid over acc = (hue, shade, coverage). k = (orbit x, y, signed half width, slope), hy = half height facing us.
void plate(inout vec3 acc, vec2 p, vec4 k, float hy, float ia, float hh)
{
    vec2 q = p - k.xy;
    float hq = hy * (1.0 + k.w * q.x);
    float a = clamp((abs(k.z) - abs(q.x)) * ia, 0.0, 1.0) * clamp((hq - abs(q.y)) * ia, 0.0, 1.0);
    acc = mix(acc, vec3(hh, 0.5 + 0.5 * step(0.0, k.z), 1.0), a);
}

vec4 render(vec2 uv)
{
    float f = 1.0 - fract(u_beat);
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0) / (1.0 + 0.04 * f * f);
    float ia = u_res.y * 0.6666667;
    float cnt = floor(count + 0.5);
    vec3 acc = vec3(hue, 0.75, 0.0);
    plate(acc, p, k0, size * 0.34, ia, hue);
    plate(acc, p, k1, size * 0.40, ia, hue + spread);
    if (cnt > 2.5)
    {
        plate(acc, p, k2, size * 0.22, ia, hue + spread * 2.0);
    }
    if (cnt > 3.5)
    {
        plate(acc, p, k3, size * 0.30, ia, hue + spread * 3.0);
    }
    if (cnt > 4.5)
    {
        plate(acc, p, k4, size * 0.15, ia, hue + spread * 4.0);
    }
    vec3 col = mix(hsv2rgb(vec3(hue + 0.5, 0.6, 0.05)), hsv2rgb(vec3(acc.x, 0.9, acc.y)), acc.z);
    return vec4(col, 1.0);
}

#endif
