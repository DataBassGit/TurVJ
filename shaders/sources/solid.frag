// @name Color
// @type source
// @scale 0.125
// @param hue 0 1 0 Hue
// @param sat 0 1 1 Sat
// @param bright 0 1 1 Bright
// Flat colour from hue/saturation/brightness. No texture reads and no trigonometry,
// so it is rendered at the smallest size and scaled up for free.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    return vec4(hsv2rgb(vec3(hue, sat, bright)), 1.0);
}
