// @name Equalizer
// @type source
// @scale 0.5
// @param bars 4 48 20 Column count
// @param segs 4 32 16 Segment count
// @param energy 0 1 0.8 Energy
// @param hue 0 1 0.33 Hue
// @param mirror 0 1 0 Mirror (0 off, 1 on)
// @param decay 0 1 0.5 Decay
// Fake spectrum analyser, no audio needed. Every bar gets a new peak height from a noise read on each beat, kicks up
// to it and falls back at the decay rate (lows are stronger than highs), with a slow wobble from a second read.
// A cap holds at the peak and sinks slowly. Segmented LED look with the hue running from the chosen colour towards red.
// Mirror grows the bars from the middle line both ways. Two texture reads, no trigonometry, half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    float nb = floor(bars + 0.5);
    float ns = floor(segs + 0.5);
    float gx = uv.x * nb;
    float bi = floor(gx);
    float lx = gx - bi;

    vec4 q = noise(vec2(bi + 0.5, mod(floor(u_beat), 200.0) + 0.5) / 256.0);
    vec4 sm = noise(vec2(bi + 0.5, u_time * 3.0 + 0.5) / 256.0);
    float fb = fract(u_beat);

    float amp = energy * (1.0 - 0.45 * bi / nb) * (0.3 + 0.7 * q.x);
    float kick = max(0.0, 1.0 - fb * (1.0 + (1.0 - decay) * 5.0) * (0.7 + 0.6 * q.y));
    float lev = clamp(amp * (0.3 + 0.7 * kick) + 0.12 * energy * (sm.x - 0.5), 0.02, 1.0);
    float cap = max(amp - fb * 0.3, lev);

    float yy = mix((uv.y - 0.08) / 0.84, abs(uv.y - 0.5) / 0.46, step(0.5, mirror));
    float inside = step(0.0, yy) * step(yy, 1.0);
    float sy = yy * ns;
    float s = floor(sy);
    float ly = sy - s;

    float lit = step(s + 0.5, lev * ns);
    float isCap = step(abs(s - min(floor(cap * ns), ns - 1.0)), 0.5);
    float gap = step(0.1, lx) * step(lx, 0.9) * step(0.12, ly) * step(ly, 0.88);

    vec3 base = hsv2rgb(vec3(hue - 0.33 * (s + 0.5) / ns, 0.9, 1.0));
    vec3 col = base * (0.07 + 0.93 * lit);
    col = mix(col, mix(base, vec3(1.0), 0.6), isCap);
    return vec4(col * (gap * inside), 1.0);
}
