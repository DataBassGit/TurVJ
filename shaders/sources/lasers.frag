// @name Lasers
// @type source
// @scale 0.5
// @param count 2 24 8 Line count
// @param speed -3 3 1 Speed
// @param thick 0 1 0.3 Thickness
// @param hue 0 1 0.35 Color
// Two sets of glowing lines sliding in opposite directions, brightened on the beat.
// Pure arithmetic (no trig, no reads), half size just keeps thin lines cheap.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 q = uv * vec2(u_aspect, 1.0) * count;
    float t = u_time * speed * 0.5;
    float w = 0.02 + 0.2 * thick;
    float dx = abs(fract(q.x + t) - 0.5);
    float dy = abs(fract(q.y - t * 0.7) - 0.5);
    float gx = w / (dx + w);
    float gy = w / (dy + w);
    gx = gx * gx * gx;
    gy = gy * gy * gy;
    float flash = 1.0 + 0.6 * (1.0 - fract(u_beat));
    vec3 ca = hsv2rgb(vec3(hue, 0.8, 1.0));
    vec3 cb = hsv2rgb(vec3(hue + 0.5, 0.8, 1.0));
    return vec4(min((ca * gx + cb * gy) * flash, 1.0), 1.0);
}
