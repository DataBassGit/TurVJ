// @name Tiles
// @type effect
// @param count 1 8 2 Count
// @param flip 0 1 0 Mirror
// @param drift -1 1 0 Offset
// Repeats the picture count x count times, optionally mirrored, with a horizontal drift.
// One texture read, no trig.
vec4 render(vec2 uv)
{
    vec2 q = uv * count + vec2(u_time * drift, 0.0);
    vec2 f = fract(q);
    vec2 m = 1.0 - abs(fract(q * 0.5) * 2.0 - 1.0);
    return src(flip > 0.5 ? m : f);
}
