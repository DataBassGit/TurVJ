// @name Oscilloscope
// @type source
// @scale 0.5
// @param lines 1 6 4 Line count
// @param ampk 0 0.3 0.1 Deflection
// @param freqk 1 16 5 Frequency
// @param speed -4 4 1 Speed
// @param hue 0 1 0.35 Color
// @param pulse 0 1 0.5 Hit
// Oscilloscope-style glowing lines: each is a sine plus smooth noise, up to six stacked (not real audio).
// One sin and one noise read per line (max 6 each), so half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 vnoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return noise((i + 0.5 + f) / 256.0);
}

vec4 render(vec2 uv)
{
    float n = floor(lines + 0.5);
    float f = 1.0 - fract(u_beat);
    float t = u_time * speed;
    float amp = ampk * (1.0 + pulse * f * 0.8);
    float boost = 1.0 + 0.6 * pulse * f;
    vec3 col = vec3(0.0, 0.015, 0.03);
    for (int i = 0; i < 6; i++) {
        float fi = float(i);
        if (fi >= n) {
            break;
        }
        float yc = (fi + 0.5) / n;
        float ph = uv.x * freqk * (1.0 + 0.27 * fi) + t * (1.0 + 0.31 * fi) + fi * 1.9;
        float nz = vnoise(vec2(uv.x * freqk * 1.7 + t * 1.3 + fi * 41.0, fi * 5.0)).x;
        float wv = sin(ph) * 0.7 + (nz - 0.5) * 0.8;
        float d = abs(uv.y - (yc + amp * wv));
        float g = 0.006 / (d + 0.006);
        g = g * g * boost;
        col += hsv2rgb(vec3(hue + fi * 0.11, 0.8, 1.0)) * g;
    }
    return vec4(min(col, vec3(1.0)), 1.0);
}
