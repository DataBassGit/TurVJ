// @name Retro: TV off
// @type effect
// @prepare
// @param collapse 0 1 0 Off (manual)
// @param onbeat 0 1 0 To tempo
// @param snow 0 1 0.4 Snow
// @param roll 0 1 0 Picture skip
// Old TV switching off: the picture squashes to a bright horizontal line (collapse 0..0.6), the line shrinks to a dot and the dot goes
// out (0.6..1). With onbeat on, a 4-beat cycle does it by itself (collapse ramps beats 2.2-3.0, stays dark, picture returns at the end).
// Static snow grows while the signal weakens. roll slips the picture vertically with a black bar at the seam.
// At the defaults (collapse 0, onbeat off, roll 0) the picture is passed through untouched with a faint snow. The earlier version had
// onbeat on by default, so the benchmark and the thumbnail often landed inside the squash phase, where the picture is stretched
// vertically around the centre and looks zoomed in.
// One picture read and one noise read per pixel; the window, beam and snow amounts are worked out once per frame in prepare().

#ifdef TV_VERTEX

// k0 = 1 / window width, 1 / window height, half height, half width    k1 = vertical collapse, horizontal collapse, collapse, active
// k2 = grain offset (xy), snow amount, fade to black    k3 = roll offset, seam bar strength, beam half length in pixels
void prepare()
{
    float tt = mod(u_time, 100.0);
    float c = collapse;
    if (floor(onbeat + 0.5) > 0.5)
    {
        float ph = fract(mod(u_beat, 64.0) * 0.25);
        c = max(c, smoothstep(0.55, 0.75, ph) * (1.0 - smoothstep(0.9, 1.0, ph)));
    }
    float a1 = clamp(c / 0.6, 0.0, 1.0);
    float a2 = clamp((c - 0.6) / 0.4, 0.0, 1.0);
    float hs = max(1.0 - a1 * a1, 0.004);
    float ws = max(1.0 - a2 * a2, 0.002);
    float act = (c > 0.001 || roll > 0.001) ? 1.0 : 0.0;
    float sa = snow * (0.08 + 0.55 * smoothstep(0.0, 0.5, c)) * (1.0 - smoothstep(0.55, 0.65, c));
    k0 = vec4(1.0 / ws, 1.0 / hs, 0.5 * hs, 0.5 * ws);
    k1 = vec4(a1, a2, c, act);
    k2 = vec4(fract(tt * 7.31), fract(tt * 3.17), sa, 1.0 - smoothstep(0.9, 1.0, c));
    k3 = vec4(roll * fract(tt * 0.4), smoothstep(0.0, 0.1, roll), 0.5 * ws * u_res.x, 0.0);
}

#else

vec4 render(vec2 uv)
{
    float g = noise(uv * (u_res * 0.00390625) + k2.xy).r;

    // Idle: the picture as it is, with the light snow only.
    if (k1.w < 0.5)
    {
        vec4 s0 = src(uv);
        return vec4(mix(s0.rgb, vec3(g), k2.z), s0.a);
    }

    // Picture squashed into the shrinking window, rolled vertically with a black bar where it wraps.
    vec2 d = uv - 0.5;
    vec2 sp = vec2(d.x * k0.x, d.y * k0.y) + 0.5;
    float yy = sp.y + k3.x;
    float seam = abs(yy - floor(yy + 0.5));
    float bar = clamp(1.0 - (seam - 0.015) * 22.222, 0.0, 1.0) * k3.y;
    vec4 s = src(vec2(sp.x, fract(yy)));
    float inside = step(abs(d.y), k0.z) * step(abs(d.x), k0.w);
    vec3 col = s.rgb * (1.0 - 0.9 * bar) * (1.0 + 2.0 * k1.x) * inside;

    // The bright beam: a thin band that gets shorter, then a dot.
    float by = clamp(1.0 - abs(d.y) * u_res.y * 0.2, 0.0, 1.0);
    float bx = clamp(1.0 - (abs(d.x) * u_res.x - k3.z + 4.0) * 0.0625, 0.0, 1.0);
    float beam = by * by * bx * k1.x * (1.0 + 2.0 * k1.y);
    col += vec3(0.9, 0.97, 1.0) * (beam * 1.6);

    // Snow over the whole screen while the signal is low, gone once the picture is a line.
    col = mix(col, vec3(g), k2.z);
    col *= k2.w;
    return vec4(clamp(col, 0.0, 1.0), s.a);
}

#endif
