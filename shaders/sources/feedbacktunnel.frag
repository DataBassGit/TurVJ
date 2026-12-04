// @name Feedback tunnel
// @type source
// @scale 0.5
// @param zoomk 0 0.08 0.02 Zoom
// @param rotk -0.1 0.1 0.02 Rotation
// @param decayk 0.5 0.99 0.92 Falloff
// @param hueshift -0.3 0.3 0.05 Color shift
// @param seedr 0.02 0.3 0.1 Seed size
// @param pulse 0 1 0.5 Hit
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Video feedback: a bright ring+cross seed on a wandering path is max()-ed with the previous frame zoomed, rotated
// and hue-shifted, times decay below 1, then clamped, so it cannot grow. Note prev() is the WHOLE composition,
// so with other layers present their picture is fed back too. One texture read and no trigonometry per pixel.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Smooth wave in -1..1 with period 1 (a sine look-alike without trig).
float sw(float x)
{
    float tr = abs(fract(x) * 2.0 - 1.0);
    return (tr * tr * (3.0 - 2.0 * tr)) * 2.0 - 1.0;
}

vec4 render(vec2 uv)
{
    vec2 asp = vec2(u_aspect, 1.0);
    vec2 c = (uv - 0.5 - vec2(ctrx, ctry)) * asp;

    // Previous frame, sampled at a slightly smaller, rotated radius (small-angle rotation, no trig).
    float cs = 1.0 - 0.5 * rotk * rotk;
    float sn = rotk;
    vec2 rc = vec2(c.x * cs - c.y * sn, c.x * sn + c.y * cs) * (1.0 - zoomk);
    vec2 uv2 = clamp(rc / asp + 0.5 + vec2(ctrx, ctry), 0.002, 0.998);
    vec3 fb = prev(uv2).rgb;

    // Hue rotation about the grey axis (Rodrigues, small angle).
    float hc = 1.0 - 0.5 * hueshift * hueshift;
    float m = (fb.r + fb.g + fb.b) * 0.33333334;
    vec3 cr = vec3(fb.b - fb.g, fb.r - fb.b, fb.g - fb.r) * 0.57735027;
    fb = fb * hc + cr * hueshift + vec3(m) * (1.0 - hc);
    fb = max(fb, vec3(0.0)) * decayk;

    // Seed: ring with a cross inside, moving on a Lissajous-like path.
    float t = u_time * 0.6;
    vec2 sp = vec2(sw(t * 0.31) * 0.45 * u_aspect, sw(t * 0.47 + 0.2) * 0.3);
    vec2 q = c - sp;
    float f = 1.0 - fract(u_beat);
    float rs = seedr * (1.0 + pulse * f * 0.5);
    float th = 0.012;
    float ql = length(q);
    float ring = 1.0 - smoothstep(th * 0.5, th, abs(ql - rs));
    float arms2 = (1.0 - smoothstep(th * 0.5, th, min(abs(q.x), abs(q.y)))) * (1.0 - smoothstep(rs * 0.75, rs * 0.9, ql));
    float seed = max(ring, arms2);
    vec3 seedcol = hsv2rgb(vec3(u_time * 0.05, 0.85, 1.0));

    vec3 col = min(max(seedcol * seed, fb), vec3(1.0));
    return vec4(col, 1.0);
}
