// @name Rows / LED
// @type effect
// @param rows 40 400 120 Rows
// @param depth 0 1 0.5 Row depth
// @param grid 0 1 0.3 LED grid
// @param roll -2 2 0 Offset
// Scanlines plus an LED-cell mask made from parabolas, with slight gain to compensate.
// One texture read, no trig.
vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    float ly = fract(uv.y * rows + u_time * roll);
    float sl = 1.0 - depth * (1.0 - 4.0 * ly * (1.0 - ly));
    float lx = fract(uv.x * rows * u_aspect);
    float mx = 1.0 - grid * (1.0 - 4.0 * lx * (1.0 - lx));
    vec3 col = c.rgb * sl * mx * (1.0 + 0.3 * (depth + grid));
    return vec4(col, c.a);
}
