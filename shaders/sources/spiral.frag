// @name Spiral
// @type source
// @scale 0.5
// @param arms 1 12 5 Arm count
// @param twistk -8 8 3 Twist
// @param speed -3 3 1 Speed
// @param sharpk 0 1 0.5 Sharpness
// @param hue 0 1 0.8 Color
// @param pulse 0 1 0.5 Hit
// @param ctrx -0.75 0.75 0 Center X
// @param ctry -0.75 0.75 0 Center Y
// Hypnotic rotating spiral: arms are a triangle wave of (angle * arms + radius * twist - time).
// One atan and one length per pixel only, but atan is costly on the Mali, so half size.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

vec4 render(vec2 uv)
{
    vec2 p = (uv - 0.5 - vec2(ctrx, ctry)) * vec2(u_aspect, 1.0) * 2.0;
    float r = length(p);
    float a = atan(p.y, p.x + 0.00001);
    float n = floor(arms + 0.5);
    float f = 1.0 - fract(u_beat);
    float ph = a * 0.15915494 * n + r * twistk - u_time * speed * 0.5 + pulse * f * 0.2;
    float tw = abs(fract(ph) * 2.0 - 1.0);
    float w = 0.48 - 0.45 * sharpk;
    float arm = smoothstep(0.5 - w, 0.5 + w, tw);
    arm = mix(0.5, arm, smoothstep(0.0, 0.12, r));
    float h = hue + r * 0.25;
    vec3 c1 = hsv2rgb(vec3(h, 0.85, 1.0));
    vec3 c2 = hsv2rgb(vec3(h + 0.5, 0.9, 0.18));
    vec3 col = mix(c2, c1, arm) * (1.0 + 0.4 * pulse * f);
    col = mix(col, c1, 1.0 - smoothstep(0.0, 0.08, r));
    return vec4(min(col, vec3(1.0)), 1.0);
}
