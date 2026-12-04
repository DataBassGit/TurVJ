// @name Duotone
// @type effect
// @param hueshd 0 1 0.65 Shadow hue
// @param huelit 0 1 0.08 Highlight hue
// @param satur 0 1 0.8 Sat
// @param amount 0 1 1 Degree
// Maps luma between a dark and a light colour of chosen hues. One texture read, no trig.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    float l = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    vec3 dark = hsv2rgb(vec3(hueshd, satur, 0.25));
    vec3 lit = hsv2rgb(vec3(huelit, satur * 0.6, 1.0));
    vec3 d = mix(dark, lit, smoothstep(0.05, 0.95, l));
    return vec4(mix(c.rgb, d, amount), c.a);
}
