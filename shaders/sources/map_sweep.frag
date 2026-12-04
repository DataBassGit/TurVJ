// @name Mapping: sweeps
// @type source
// @scale 0.5
// @prepare
// @param speed 0.25 4 1 Sweeps per 2 beats
// @param width 0 1 0.25 Line width
// @param trail 0 1 0.5 Trail
// @param amode 0 4 0 Angle (auto/0/45/90/135)
// @param mirror 0 1 0 Mirroring
// @param hue 0 1 0.55 Hue
// @param hue2 0 0.5 0.15 Trail color
// A bright line crosses the frame with a fading trail behind it, locked to the beat. The angle steps through 0, 135, 90 and 45
// degrees from sweep to sweep (mode 0) or stays at one of the four (modes 1 to 4); with mirror a second line comes from the
// opposite side. The head is whitish, the trail takes the second colour (hue + hue2).
// Direction, position and widths are worked out once per frame in prepare(). Per pixel: a dot product and a few clamps, no
// trigonometry and no texture reads; half size.

#ifdef TV_VERTEX

vec2 dirOf(float ai)
{
    vec2 n = vec2(1.0, 0.0);
    n = ai > 0.5 ? vec2(0.70710678, 0.70710678) : n;
    n = ai > 1.5 ? vec2(0.0, 1.0) : n;
    n = ai > 2.5 ? vec2(-0.70710678, 0.70710678) : n;
    return n;
}

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// k0 = direction xy, head position, mirror on     k1 = half width of the line, trail length
// k2 = head colour    k3 = trail colour
void prepare()
{
    float sc = u_beat * speed * 0.5;
    float md = floor(amode + 0.5);
    float ai = md < 0.5 ? mod(floor(sc) * 3.0, 4.0) : md - 1.0;
    vec2 n = dirOf(ai);
    float ext = 0.5 * (abs(n.x) * u_aspect + abs(n.y));
    float f = 1.0 - fract(u_beat);
    float wd = (0.006 + 0.1 * width) * (1.0 + 0.4 * f * f);
    float trl = 0.05 + trail * 0.9;
    float c = mix(-ext - wd, ext + wd + trl, fract(sc));
    k0 = vec4(n, c, step(0.5, mirror));
    k1 = vec4(wd, trl, 0.0, 0.0);
    k2 = vec4(hsv2rgb(vec3(hue, 0.3, 1.0)), 1.0);
    k3 = vec4(hsv2rgb(vec3(hue + hue2, 0.9, 1.0)), 1.0);
}

#else

// d = signed distance ahead of the head along the motion: x = bright core, y = trail.
vec2 sweep(float d, float wd, float trl, float aa)
{
    float core = 1.0 - smoothstep(wd, wd + aa, abs(d));
    float t = clamp(1.0 + d / trl, 0.0, 1.0);
    return vec2(core, t * t * 0.85 * step(d, 0.0));
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0);
    float s = dot(p, k0.xy);
    float aa = 1.5 / u_res.y;
    vec2 a = sweep(s - k0.z, k1.x, k1.y, aa);
    vec2 b = sweep(-s - k0.z, k1.x, k1.y, aa) * k0.w;
    vec2 v = max(a, b);
    vec3 col = k3.rgb * v.y;
    col = mix(col, k2.rgb, v.x);
    return vec4(col, 1.0);
}

#endif
