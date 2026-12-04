// @name Tint
// @type effect
// @param hue 0 1 0.6 Hue
// @param satur 0 1 0.7 Sat
// @param amount 0 1 1 Degree
// Maps brightness onto black -> chosen colour -> white (tint to a hue).
// One texture read, no trig.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    float l = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    vec3 tint = hsv2rgb(vec3(hue, satur, 1.0));
    vec3 col = l < 0.5 ? tint * (l * 2.0) : mix(tint, vec3(1.0), l * 2.0 - 1.0);
    return vec4(mix(c.rgb, col, amount), c.a);
}
