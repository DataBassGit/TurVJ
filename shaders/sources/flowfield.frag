// @name Liquid marble
// @type source
// @scale 0.5
// @param zoomk 0.5 6 2 Scale
// @param speed 0 3 0.6 Speed
// @param warpk 0 3 1.2 Twist
// @param veinsk 0 1 0.5 Veins
// @param hue 0 1 0.1 Color
// @param pulse 0 1 0.4 Hit
// Domain-warped smooth noise (liquid / marble / ink): the first lookup warps the second, which warps the third.
// Three texture reads and no trigonometry per pixel; half size because the content is soft anyway.
vec3 hsv2rgb(vec3 c)
{
    vec3 k = clamp(abs(mod(c.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);
    return c.z * mix(vec3(1.0), k, c.y);
}

// Value noise with a smooth (cubic) fade instead of plain bilinear; p is in noise texels.
vec4 vnoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return noise((i + 0.5 + f) / 256.0);
}

vec4 render(vec2 uv)
{
    vec2 q = (uv - 0.5) * vec2(u_aspect, 1.0) * zoomk;
    float t = u_time * speed;
    float f = 1.0 - fract(u_beat);
    float wk = warpk * (1.0 + pulse * f * 0.6);
    vec2 w1 = vnoise(q + vec2(t * 0.35, -t * 0.25)).xy - 0.5;
    vec2 w2 = vnoise(q * 1.7 + wk * 2.0 * w1 + vec2(-t * 0.3, t * 0.4) + 11.7).xy - 0.5;
    float v = vnoise(q + wk * 2.4 * w2 + vec2(t * 0.1, 5.3)).x;
    v = clamp((v - 0.5) * 2.4 + 0.5, 0.0, 1.0);
    float tw = abs(fract(v * 4.0) * 2.0 - 1.0);
    float vein = (1.0 - smoothstep(0.0, 0.14, tw)) * veinsk;
    float h = hue + v * 0.55 + w2.x * 0.5;
    vec3 col = hsv2rgb(vec3(h, 0.75, 0.3 + 0.7 * v));
    col += hsv2rgb(vec3(h + 0.5, 0.3, 1.0)) * vein * 0.6;
    return vec4(min(col, vec3(1.0)), 1.0);
}
