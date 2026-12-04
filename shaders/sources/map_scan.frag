// @name Mapping: building scan
// @type source
// @scale 0.5
// @prepare
// @param floors 3 40 14 Floors
// @param columns 3 60 20 Window columns
// @param speed 0 4 1 Floors per beat
// @param winfill 0.2 0.95 0.6 Window size
// @param lit 0 1 0.35 Lit windows
// @param hue 0 1 0.12 Hue
// @param vline 0 1 0.4 Vertical beam
// A façade for mapping onto a building: a grid of window cells (floors x columns). A bright floor climbs with the beat (stepping up
// and easing in) leaving a fading trail below it, random windows are lit and re-rolled on the beats (one noise read; some windows
// every beat, some every second or fourth beat), the floor boundaries carry a thin outline that pulses, and a vertical scan line
// crosses the building every eight beats.
// The four colours, the climbing floor, the beat pulse and the pixel scales are worked out once per frame in prepare(). Per pixel:
// one noise read and plain arithmetic, no trigonometry, no division, no mod; half size.

#ifdef TV_VERTEX

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// k0 = window-off colour, bright floor (current, fractional)    k1 = cool colour, beat pulse squared
// k2 = warm colour A, scan line position    k3 = warm colour B, whole beats mod 256
// k4 = 1 / columns, window edge scales (x, y) in 1 / aa, floor outline scale in 1 / pixels
void prepare()
{
    float nf = floor(floors + 0.5);
    float nc = floor(columns + 0.5);
    float ps = u_beat * speed;
    float f = 1.0 - fract(u_beat);
    k0 = vec4(hsv2rgb(vec3(hue + 0.55, 0.5, 0.16)), mod(floor(ps) + smoothstep(0.0, 0.3, fract(ps)), nf));
    k1 = vec4(hsv2rgb(vec3(hue + 0.45, 0.45, 1.0)), f * f);
    k2 = vec4(hsv2rgb(vec3(hue, 0.75, 0.95)), fract(u_beat * 0.125));
    k3 = vec4(hsv2rgb(vec3(hue + 0.04, 0.75, 0.95)), mod(floor(u_beat), 256.0));
    k4 = vec4(1.0 / nc, u_res.x / (1.5 * nc), u_res.y / (1.5 * nf), u_res.y / nf);
}

#else

vec4 render(vec2 uv)
{
    float nf = floor(floors + 0.5);
    float nc = floor(columns + 0.5);
    vec2 g = vec2(uv.x * nc, uv.y * nf);
    vec2 cell = floor(g);
    vec2 fc = g - cell;

    // Window rectangle inside the cell, anti-aliased over about 1.5 pixels.
    vec2 wd = clamp((0.5 * winfill - abs(fc - 0.5)) * k4.yz, 0.0, 1.0);
    float win = wd.x * wd.y;

    // Lit windows: each cell re-rolls every beat, every second or every fourth beat (three groups of cells).
    float gp = fract((cell.x + 2.0 * cell.y) * 0.33333334);
    float seed = floor(k3.w * (1.0 - 0.5 * step(0.2, gp) - 0.25 * step(0.5, gp)));
    vec4 n = noise((cell + 0.5 + vec2(seed * 13.0, seed * 29.0)) * 0.00390625);
    float on = step(n.x, lit);

    // The bright floor: whole beats step it up one or more floors, easing in; below it a trail fades out.
    float dd = k0.w - cell.y;
    dd += nf * (1.0 - step(0.0, dd));
    float glow = clamp(1.0 - dd * 0.45, 0.0, 1.0);
    glow *= glow;

    // The vertical scan line.
    float vt = clamp(1.0 - abs((cell.x + 0.5) * k4.x - k2.w) * 16.666667, 0.0, 1.0);
    float vl = vline * vt * vt;

    float gv = max(glow, vl);
    vec3 wcol = mix(k0.rgb, mix(k2.rgb, k3.rgb, n.y), on);
    wcol = mix(wcol, k1.rgb, gv * (0.75 + 0.25 * k1.w));
    wcol *= 0.4 + 0.6 * max(on, gv);
    vec3 col = mix(k0.rgb * 0.375, wcol, win);

    // Floor boundary outline (about 2 pixels thick), pulsing with the beat and stronger on the bright floor.
    float ol = clamp(2.0 - min(fc.y, 1.0 - fc.y) * k4.w, 0.0, 1.0);
    col += k1.rgb * (ol * (0.12 + 0.5 * k1.w * (0.4 + glow)));
    return vec4(min(col, vec3(1.0)), 1.0);
}

#endif
