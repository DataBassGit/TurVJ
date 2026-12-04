// @name Retro: vector monitor
// @type effect
// @param thr 0.02 0.8 0.25 Edge thresh
// @param glow 0 3 1.2 Glow
// @param decay 0.005 0.2 0.04 Decay
// @param hue 0 1 0.33 Phosphor color
// Vector display: only the edges of the picture are drawn, as glowing phosphor lines over black, with a white-hot core.
// The trail uses subtractive decay, max(edge, prev - decay), so lines fade out linearly like a real phosphor.
// Caveat: prev() is the whole previous composition, not only this layer. The edge gain gets a small kick on the beat.
// Four picture reads and one prev read per pixel, no loops.
float luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 o = vec2(1.5) / u_res;
    vec4 sr = src(uv + vec2(o.x, 0.0));
    float gx = luma(sr.rgb) - luma(src(uv - vec2(o.x, 0.0)).rgb);
    float gy = luma(src(uv + vec2(0.0, o.y)).rgb) - luma(src(uv - vec2(0.0, o.y)).rgb);
    float f = 1.0 - fract(u_beat);
    float e = length(vec2(gx, gy)) * 3.0 * (1.0 + 0.25 * f * f);

    float core = smoothstep(thr, thr + 0.15, e);
    float halo = clamp(e - thr * 0.6, 0.0, 1.0) * glow * 0.35;
    vec3 ph = hsv2rgb(vec3(hue, 0.85, 1.0));
    vec3 edge = ph * (core + halo) + vec3(0.3) * core * core;

    vec3 tr = prev(uv).rgb - vec3(decay);
    return vec4(clamp(max(edge, tr), 0.0, 1.0), sr.a);
}
