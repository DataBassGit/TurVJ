// @name Retro: counter
// @type source
// @scale 0.5
// @prepare
// @param digits 2 4 3 Digit count
// @param mode 0 2 0 Mode (bar.beat / beats / countdown)
// @param start 1 999 16 Count from
// @param size 0.2 0.7 0.45 Size
// @param hue 0 1 0 Hue
// @param glow 0 1 0.6 Glow
// @param slant -0.4 0.4 0.12 Slope
// Large 7-segment digits, every segment a rectangle test. Mode 0 shows bar.beat (the last digit is the beat 1..4, the
// rest the bar, with a decimal point), mode 1 counts beats up, mode 2 counts down from "Odpočet od" and starts again.
// The digit values and their segment masks are worked out once per frame in prepare(); a pixel looks at one digit only.
// Unlit segments stay as a faint ghost. Half size, no texture reads.

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

#ifdef TV_VERTEX

const int SEG[10] = int[10](63, 6, 91, 79, 102, 109, 125, 7, 127, 111);

// k0 = segment masks of the four digits (leftmost first)   k1 = digit count, 1 when the point is shown   k2 = colour
void prepare()
{
    int ni = int(clamp(floor(digits + 0.5), 2.0, 4.0));
    int lim = 1;
    for (int j = 0; j < 4; j++)
    {
        if (j < ni) lim *= 10;
    }
    int b = int(mod(floor(max(u_beat, 0.0)), 100000.0));
    int bar = b / 4;
    int v0 = ((bar + 1) % (lim / 10)) * 10 + (b - bar * 4 + 1);
    int v1 = b % lim;
    int st = int(floor(start + 0.5));
    int v2 = (st - b % (st + 1)) % lim;
    int md = int(floor(mode + 0.5));
    int v = md == 0 ? v0 : (md == 1 ? v1 : v2);

    vec4 mk = vec4(0.0);
    for (int i = 0; i < 4; i++)
    {
        int dv = 1;
        for (int j = 0; j < 3; j++)
        {
            if (j < ni - 1 - i) dv *= 10;
        }
        float mm = float(SEG[(v / dv) % 10]);
        if (i < ni) mk[i] = mm;
    }
    k0 = mk;
    k1 = vec4(float(ni), md == 0 ? 1.0 : 0.0, 0.0, 0.0);
    k2 = vec4(hsv2rgb(vec3(hue, 0.75, 1.0)), 1.0);
}

#else

// One segment: a lit part, a faint ghost when off, and a halo that fades with the distance from the rectangle.
float bx(vec2 p, vec2 lo, vec2 hi, float on, float gk, float gl)
{
    vec2 dv = max(lo - p, p - hi);
    float d = max(dv.x, dv.y);
    float h = clamp(1.0 - d * gk, 0.0, 1.0);
    return step(d, 0.0) * (on + 0.07 * (1.0 - on)) + on * gl * h * h;
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0);
    float n = k1.x;
    float ly = p.y / size + 0.5;
    float u = p.x / size - slant * (ly - 0.5) + (n * 0.9 - 0.35) * 0.5;
    float idx = floor((u + 0.175) / 0.9);
    float lx = u - idx * 0.9;
    float ok = step(0.0, idx) * step(idx, n - 1.0);
    float mk = idx < 0.5 ? k0.x : (idx < 1.5 ? k0.y : (idx < 2.5 ? k0.z : k0.w));
    int mi = int(mk);

    vec2 q = vec2(lx, ly);
    float gk = 1.0 / (0.02 + 0.1 * glow);
    float gl = 0.9 * glow;
    float s = bx(q, vec2(0.12, 0.90), vec2(0.43, 1.00), float(mi & 1), gk, gl);
    s += bx(q, vec2(0.45, 0.56), vec2(0.55, 0.94), float((mi >> 1) & 1), gk, gl);
    s += bx(q, vec2(0.45, 0.06), vec2(0.55, 0.44), float((mi >> 2) & 1), gk, gl);
    s += bx(q, vec2(0.12, 0.00), vec2(0.43, 0.10), float((mi >> 3) & 1), gk, gl);
    s += bx(q, vec2(0.00, 0.06), vec2(0.10, 0.44), float((mi >> 4) & 1), gk, gl);
    s += bx(q, vec2(0.00, 0.56), vec2(0.10, 0.94), float((mi >> 5) & 1), gk, gl);
    s += bx(q, vec2(0.12, 0.45), vec2(0.43, 0.55), float((mi >> 6) & 1), gk, gl);
    float dpf = k1.y * step(abs(idx - (n - 2.0)), 0.5);
    s += dpf * bx(q, vec2(0.62, 0.00), vec2(0.74, 0.12), 1.0, gk, gl);

    float lum = s * ok;
    float f = 1.0 - fract(u_beat);
    vec3 col = k2.rgb * lum * (1.0 + 0.3 * f * f);
    col += vec3(0.4 * max(lum - 1.0, 0.0));
    return vec4(min(col, vec3(1.0)), 1.0);
}

#endif
