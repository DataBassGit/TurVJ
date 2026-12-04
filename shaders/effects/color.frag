// @name Colors
// @type effect
// @param bright -1 1 0 Bright
// @param contrast 0 2 1 Contrast
// @param sat 0 2 1 Sat
// @param warmth -1 1 0 Temp
// Brightness, contrast, saturation and a warm/cool tilt in one pass.
// One texture read and a handful of multiplies.
vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    vec3 col = c.rgb + bright;
    col = (col - 0.5) * contrast + 0.5;
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(l), col, sat);
    col += vec3(warmth * 0.1, 0.0, -warmth * 0.1);
    return vec4(clamp(col, 0.0, 1.0), c.a);
}
