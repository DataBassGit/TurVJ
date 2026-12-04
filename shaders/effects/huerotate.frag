// @name Hue shift
// @type effect
// @param hueshift 0 1 0.25 Hue shift
// @param cycle -3 3 0 Cycle speed
// @param amount 0 1 1 Degree
// Rotates hue through RGB->HSV->RGB without trig. One texture read plus light
// branching arithmetic, fine at full size.
vec3 rgb2hsv(vec3 c)
{
    float mx = max(c.r, max(c.g, c.b));
    float d = mx - min(c.r, min(c.g, c.b));
    float h = 0.0;
    if (d > 0.0001) {
        if (mx == c.r) {
            h = mod((c.g - c.b) / d, 6.0);
        } else if (mx == c.g) {
            h = (c.b - c.r) / d + 2.0;
        } else {
            h = (c.r - c.g) / d + 4.0;
        }
    }
    return vec3(h / 6.0, d / max(mx, 0.0001), mx);
}

vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec4 c = src(uv);
    vec3 h = rgb2hsv(c.rgb);
    h.x = fract(h.x + hueshift + u_time * cycle * 0.1);
    return vec4(mix(c.rgb, hsv2rgb(h), amount), c.a);
}
