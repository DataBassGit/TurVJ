// @name Stripes
// @type source
// @scale 0.5
// @param count 1 40 8 Count
// @param speed -3 3 0.5 Speed
// @param tilt 0 1 0.1 Angle
// @param soft 0 1 0.2 Softness
// Moving bars, each with a random colour taken from one noise() texel. Two trig calls
// and one texture read per pixel at half size.
vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5) * vec2(u_aspect, 1.0);
    float a = tilt * 3.14159;
    float x = p.x * cos(a) + p.y * sin(a);
    float q = x * count + u_time * speed;
    float id = floor(q);
    float tri = abs(fract(q) * 2.0 - 1.0);
    float edge = 0.01 + 0.48 * soft;
    float m = 1.0 - smoothstep(0.5 - edge, 0.5 + edge, tri);
    vec3 tint = 0.35 + 0.65 * noise(vec2(id + 0.5, 0.5) / 256.0).rgb;
    return vec4(tint * m, 1.0);
}
