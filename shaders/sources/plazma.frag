// @name Plasma
// @type source
// @scale 0.5
// @param speed 0 3 1 Speed
// @param zoom 1 12 5 Scale
// @param hue 0 1 0 Color
// Classic sine plasma. Four sines per pixel: rendered at half size because
// trigonometry is what is expensive on the Mali-G31.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0) * zoom;
    float t = u_time * speed;
    float v = sin(p.x + t) + sin(p.y * 1.3 - t * 0.7) + sin((p.x + p.y) * 0.7 + t * 0.5) +
              sin(length(p) * 1.5 - t);
    vec3 c = 0.5 + 0.5 * cos(v * 1.2 + 6.2832 * (hue + vec3(0.0, 0.33, 0.67)));
    return vec4(c, 1.0);
}
