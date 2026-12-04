// @name Circles
// @type source
// @scale 0.5
// @param count 1 20 6 Count
// @param speed -3 3 1 Speed
// @param pulse 0 1 0.6 Hit
// @param hue 0 1 0.55 Color
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Concentric rings that ripple outwards and kick on each beat. One sqrt and a three-sin
// palette per pixel, rendered at half size.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0);
    float r = length(p);
    float f = 1.0 - fract(u_beat);
    float d = r * count - u_time * speed - pulse * f * 0.5;
    float tri = abs(fract(d) * 2.0 - 1.0);
    float ring = 1.0 - smoothstep(0.05, 0.6, tri);
    vec3 c = 0.5 + 0.5 * cos(6.2832 * (hue + r * 0.4 + vec3(0.0, 0.33, 0.67)));
    return vec4(c * ring * (1.0 + pulse * f * 0.8), 1.0);
}
