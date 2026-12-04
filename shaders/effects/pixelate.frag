// @name Mosaic
// @type effect
// @param blocks 4 240 60 Blocks across
// @param pump 0 1 0 Hit per beat
// Square-block mosaic; the block count can dip on each beat. One texture read, no trig.
vec4 render(vec2 uv)
{
    float b = max(blocks * (1.0 - pump * 0.6 * (1.0 - fract(u_beat))), 2.0);
    vec2 cell = vec2(1.0 / b, u_aspect / b);
    vec2 q = (floor(uv / cell) + 0.5) * cell;
    return src(q);
}
