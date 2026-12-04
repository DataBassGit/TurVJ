// @name Globe
// @type source
// @scale 0.5
// @prepare
// @param size 0.15 0.5 0.38 Size
// @param speed -2 2 0.4 Rotation speed
// @param grid 2 12 6 Grid density
// @param dots 0 1 0 Lines / dots (0 lines, 1 dots)
// @param hue 0 1 0.55 Hue
// @param tilt -1 1 0.4 Axis tilt
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// A flat-shaded sphere with a latitude / longitude grid drawn as lines or as dots at the crossings. The sphere is
// analytic (one sqrt), the pixel's normal is turned into globe coordinates with a matrix built once per frame in
// prepare() (spin around the axis, tilt of the axis), then one asin and one atan give latitude and longitude.
// Two tones, lit from the upper left. No texture reads, half size.

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

// k0.xyz, k1.xyz, k2.xyz = rows of the matrix screen -> globe   k0.w = whole number of grid lines
// k3 = light colour   k4 = dark colour
void prepare()
{
    float a = u_time * speed;
    float b = tilt * 0.9;
    float ca = cos(a);
    float sa = sin(a);
    float cb = cos(b);
    float sb = sin(b);
    k0 = vec4(ca, sa * sb, -sa * cb, floor(grid + 0.5));
    k1 = vec4(0.0, cb, sb, 0.0);
    k2 = vec4(sa, -ca * sb, ca * cb, 0.0);
    k3 = vec4(hsv2rgb(vec3(hue, 0.55, 0.95)), 1.0);
    k4 = vec4(hsv2rgb(vec3(hue + 0.04, 0.8, 0.32)), 1.0);
}

#else

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0) / size;
    float r2 = dot(p, p);
    vec3 n = vec3(p, sqrt(max(1.0 - r2, 0.0)));

    float gx = dot(n, k0.xyz);
    float gy = dot(n, k1.xyz);
    float gz = dot(n, k2.xyz);
    float la = asin(clamp(gy, -1.0, 1.0)) * (k0.w * 0.3183099);
    float lo = atan(gx, gz + 0.0001) * (k0.w * 0.3183099);
    float dla = abs(fract(la + 0.5) - 0.5);
    float dlo = abs(fract(lo + 0.5) - 0.5);

    float ln = max(clamp((0.06 - dla) * 20.0 + 0.5, 0.0, 1.0), clamp((0.06 - dlo) * 20.0 + 0.5, 0.0, 1.0));
    float dt = clamp((0.0256 - dla * dla - dlo * dlo) * 60.0, 0.0, 1.0);
    float gm = mix(ln, dt, step(0.5, dots));

    float lit = step(0.15, dot(n, vec3(-0.5, 0.6, 0.62)));
    vec3 body = mix(k4.rgb, k3.rgb, lit);
    vec3 gcol = mix(vec3(1.0), k3.rgb, 0.3) * (0.55 + 0.45 * lit);
    vec3 col = mix(body, gcol, gm);
    col += k3.rgb * (0.4 * clamp((r2 - 0.85) * 6.0, 0.0, 1.0));

    float e = clamp((1.0 - r2) * size * u_res.y * 0.5, 0.0, 1.0);
    return vec4(mix(k4.rgb * 0.12, col, e), 1.0);
}

#endif
